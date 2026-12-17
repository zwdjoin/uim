#include "resource_internal.h"

#include "core_runtime_internal.h"
#include "memory_internal.h"
#include "operation_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define RESOURCE_PROTOCOL_V1 UINT32_C(1)
#define RESOURCE_QUERY_SIZE_V1 20U
#define RESOURCE_RESULT_SIZE_V1 UIM_CORE_RESOURCE_MAX_QUERY_PAYLOAD_V1
#define RESOURCE_QUERY_LIMIT 1024U
#define RESOURCE_CACHE_LIMIT 4096U

typedef struct resource_pending {
  uint64_t request_id;
  uint64_t requester_generation;
  uint64_t deadline_ns;
  uint8_t peer_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  unsigned char active;
} resource_pending_t;

typedef struct resource_cache {
  uim_core_resource_cache_entry_v1_t entry;
  unsigned char active;
} resource_cache_t;

struct uim_resource_manager {
  uim_pool_t *pool;
  uim_core_runtime_t *owner;
  size_t in_flight_capacity, response_capacity, cache_capacity;
  size_t allowed_peer_count, response_head, response_count;
  uint64_t cache_ttl_ns, request_timeout_ns, next_request_id;
  unsigned char request_exhausted;
  resource_pending_t *pending;
  uim_core_resource_response_v1_t *responses;
  resource_cache_t *cache;
  uim_core_resource_peer_v1_t *allowed_peers;
};

static int zeros64(const uint64_t *p, size_t n) {
  size_t i;
  for (i = 0U; i < n; ++i) if (p[i] != 0U) return 0;
  return 1;
}
static int all_zero(const uint8_t *p, size_t n) {
  uint8_t v = 0U; size_t i;
  for (i = 0U; i < n; ++i) v |= p[i];
  return v == 0U;
}
static int add_size(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a) return 0;
  *out = a + b; return 1;
}
static int mul_size(size_t a, size_t b, size_t *out) {
  if (b != 0U && a > SIZE_MAX / b) return 0;
  *out = a * b; return 1;
}
static size_t place_array(size_t end, size_t count, size_t item,
                           size_t *offset) {
  size_t bytes;
  if (!mul_size(count, item, &bytes) || end > SIZE_MAX - bytes) return 0U;
  *offset = end;
  return end + bytes;
}
static uint32_t read_u32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
         ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}
static uint64_t read_u64(const unsigned char *p) {
  uint64_t v = 0U; size_t i;
  for (i = 0U; i < 8U; ++i) v = (v << 8U) | p[i];
  return v;
}
static void write_u32(unsigned char *p, uint32_t v) {
  p[0] = (unsigned char)(v >> 24U); p[1] = (unsigned char)(v >> 16U);
  p[2] = (unsigned char)(v >> 8U); p[3] = (unsigned char)v;
}
static void write_u64(unsigned char *p, uint64_t v) {
  size_t i; for (i = 0U; i < 8U; ++i) p[7U - i] = (unsigned char)(v >> (i * 8U));
}
static void set_expiry(uint64_t now, uint64_t ttl, uint64_t *out) {
  *out = ttl > UINT64_MAX - now ? UINT64_MAX : now + ttl;
}
static int allowed_peer(const uim_resource_manager_t *m, const uint8_t *id) {
  size_t i;
  for (i = 0U; i < m->allowed_peer_count; ++i)
    if (memcmp(m->allowed_peers[i].device_id, id,
               UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) return 1;
  return 0;
}
static uim_status_t validate_local_time(const uim_core_runtime_t *r,
                                        const uim_time_point_v1_t *now) {
  if (r == NULL || now == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (now->struct_size != sizeof(*now) ||
      now->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(now->reserved, 2U) || now->uncertainty_ns != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (now->time_domain_id != r->domain || now->epoch_id != r->epoch)
    return UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH;
  if (r->has_now && now->nanoseconds < r->last_now)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  return UIM_OK;
}
static uim_status_t map_pool(uim_status_t s) {
  return s == UIM_OK || s == UIM_ERR_BUDGET_EXCEEDED ||
      s == UIM_ERR_OUT_OF_MEMORY || s == UIM_ERR_BUSY ? s : UIM_ERR_INTERNAL;
}
static uim_status_t send_peer(uim_core_runtime_t *r, const uint8_t *peer,
    uint32_t type, const void *payload, uint64_t size, uint64_t now_ns) {
  uint64_t address = 0U, generation = 0U;
  uim_core_message_id_v1_t id;
  /* Resource calls carry explicit local virtual time. Keep the generic
     messaging/routing send path on that same monotonic point. */
  if (!r->has_now || now_ns > r->last_now) {
    r->last_now = now_ns;
    r->has_now = 1U;
  }
  if (uim_identity_resolve_peer(r->identity, peer, r->last_now,
        &address, &generation))
    return uim_core_runtime_message_send(r, address, type, payload, size, &id);
  if (r->routing == NULL) return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  return uim_core_runtime_routed_message_send(r, peer, type, payload, size, &id);
}

uim_status_t uim_resource_snapshot(const uim_core_runtime_t *r,
    const uim_time_point_v1_t *now, uim_core_resource_snapshot_v1_t *out) {
  uim_core_resource_snapshot_v1_t v;
  uim_memory_stats_t memory;
  uim_core_state_t state;
  size_t op_cap = 0U, active = 0U, completion_cap = 0U, completion_used = 0U;
  if (r == NULL || now == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_RESOURCE_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(out->reserved, 2U) || out->reserved0 != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted) return UIM_ERR_INVALID_STATE;
  {
    uim_status_t time_status = validate_local_time(r, now);
    if (time_status != UIM_OK) return time_status;
  }
  if (uim_core_get_state(r->core, &state) != UIM_OK ||
      (state != UIM_STATE_READY && state != UIM_STATE_RUNNING &&
       state != UIM_STATE_STOPPED)) return UIM_ERR_INVALID_STATE;
  if (uim_core_memory_stats(r->core, &memory) != UIM_OK) return UIM_ERR_INTERNAL;
  if (memory.committed_bytes > memory.budget_bytes) return UIM_ERR_INTERNAL;
  uim_operation_manager_resource_stats(r->operations, &op_cap, &active,
      &completion_cap, &completion_used);
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v); v.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
  v.runtime_state = state; v.time_domain_id = r->domain; v.epoch_id = r->epoch;
  v.observed_at_ns = now->nanoseconds;
  v.memory_budget_bytes = memory.budget_bytes;
  v.memory_committed_bytes = memory.committed_bytes;
  v.memory_available_bytes = memory.budget_bytes - memory.committed_bytes;
  v.operation_capacity = (uint64_t)op_cap;
  v.active_operations = (uint64_t)active;
  v.completion_capacity = (uint64_t)completion_cap;
  v.reserved_completion_slots = (uint64_t)completion_used;
  v.capability_capacity = (uint64_t)uim_capability_registry_capacity(r->capabilities);
  v.capability_count = (uint64_t)uim_capability_registry_count(r->capabilities);
  if (v.memory_committed_bytes > v.memory_budget_bytes || v.active_operations > v.operation_capacity ||
      v.reserved_completion_slots > v.completion_capacity ||
      v.capability_count > v.capability_capacity) return UIM_ERR_INTERNAL;
  *out = v;
  return UIM_OK;
}

static int valid_snapshot(const uim_core_resource_snapshot_v1_t *s) {
  return s->struct_size == sizeof(*s) &&
      s->abi_version == UIM_CORE_RESOURCE_ABI_VERSION_1 &&
      s->reserved0 == 0U && zeros64(s->reserved, 2U) &&
      s->runtime_state == UIM_STATE_RUNNING && s->time_domain_id != 0U &&
      s->epoch_id != 0U && s->memory_committed_bytes <= s->memory_budget_bytes &&
      s->memory_available_bytes == s->memory_budget_bytes - s->memory_committed_bytes &&
      s->active_operations <= s->operation_capacity &&
      s->reserved_completion_slots <= s->completion_capacity &&
      s->capability_count <= s->capability_capacity;
}

uim_status_t uim_resource_open(uim_core_runtime_t *r,
    const uim_core_resource_config_v1_t *c,
    const uim_core_resource_peer_v1_t *allowed, size_t allowed_count,
    uim_resource_manager_t **out) {
  size_t end, po, ro, co, ao, bytes, i, j;
  uim_pool_t *pool = NULL; uim_pool_config_t pc; void *storage = NULL;
  uim_resource_manager_t *m; uim_status_t s;
  if (r == NULL || c == NULL || out == NULL || *out != NULL ||
      c->struct_size != sizeof(*c) || c->abi_version != UIM_CORE_RESOURCE_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (c->max_in_flight == 0U || c->max_in_flight > RESOURCE_QUERY_LIMIT ||
      c->response_capacity < c->max_in_flight || c->response_capacity > RESOURCE_QUERY_LIMIT ||
      c->cache_capacity == 0U || c->cache_capacity > RESOURCE_CACHE_LIMIT ||
      c->cache_ttl_ns == 0U || c->request_timeout_ns == 0U ||
      allowed_count > UIM_CORE_RESOURCE_MAX_ALLOWED_PEERS_V1 ||
      (allowed_count != 0U && allowed == NULL) || !zeros64(c->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < allowed_count; ++i) {
    if (all_zero(allowed[i].device_id, sizeof(allowed[i].device_id)) ||
        !zeros64(allowed[i].reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
    for (j = 0U; j < i; ++j)
      if (memcmp(allowed[i].device_id, allowed[j].device_id,
                 UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) return UIM_ERR_INVALID_ARGUMENT;
  }
  end = sizeof(*m);
  end = place_array(end, (size_t)c->max_in_flight, sizeof(resource_pending_t), &po);
  if (end == 0U) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  end = place_array(end, (size_t)c->response_capacity,
      sizeof(uim_core_resource_response_v1_t), &ro);
  if (end == 0U) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  end = place_array(end, (size_t)c->cache_capacity, sizeof(resource_cache_t), &co);
  if (end == 0U) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  end = place_array(end, allowed_count, sizeof(uim_core_resource_peer_v1_t), &ao);
  if (end == 0U || !add_size(end, 0U, &bytes)) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  pc.capacity = 1U; pc.object_size = bytes; pc.alignment = _Alignof(max_align_t);
  s = uim_pool_open(r->core, &pc, &pool); if (s != UIM_OK) return s;
  s = uim_pool_take(pool, &storage);
  if (s != UIM_OK) { (void)uim_pool_close(&pool); return map_pool(s); }
  memset(storage, 0, bytes); m = (uim_resource_manager_t *)storage;
  m->pool = pool; m->owner = r; m->in_flight_capacity = (size_t)c->max_in_flight;
  m->response_capacity = (size_t)c->response_capacity;
  m->cache_capacity = (size_t)c->cache_capacity; m->allowed_peer_count = allowed_count;
  m->cache_ttl_ns = c->cache_ttl_ns; m->request_timeout_ns = c->request_timeout_ns;
  m->next_request_id = 1U; m->pending = (resource_pending_t *)((unsigned char *)storage + po);
  m->responses = (uim_core_resource_response_v1_t *)((unsigned char *)storage + ro);
  m->cache = (resource_cache_t *)((unsigned char *)storage + co);
  m->allowed_peers = (uim_core_resource_peer_v1_t *)((unsigned char *)storage + ao);
  if (allowed_count != 0U) memcpy(m->allowed_peers, allowed,
      allowed_count * sizeof(*m->allowed_peers));
  *out = m; return UIM_OK;
}

static size_t active_pending(const uim_resource_manager_t *m) {
  size_t i, n = 0U;
  for (i = 0U; i < m->in_flight_capacity; ++i) n += m->pending[i].active != 0U;
  return n;
}

static void make_response(uim_core_resource_response_v1_t *out, uint32_t status,
    const uint8_t *device, uint64_t session, uint64_t request_id) {
  memset(out, 0, sizeof(*out)); out->struct_size = sizeof(*out);
  out->abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1; out->status = status;
  memcpy(out->source_device_id, device, UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  out->source_session_generation = session; out->request_id = request_id;
}
static uim_status_t queue_response(uim_resource_manager_t *m,
    const uim_core_resource_response_v1_t *v) {
  size_t tail;
  if (m->response_count >= m->response_capacity) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  tail = (m->response_head + m->response_count) % m->response_capacity;
  m->responses[tail] = *v; ++m->response_count; return UIM_OK;
}
static int cache_expired(const resource_cache_t *c, uint64_t now) {
  return !c->active || (c->entry.expires_at_ns != UINT64_MAX &&
                        c->entry.expires_at_ns <= now);
}
static void cache_insert(uim_resource_manager_t *m,
    const uim_core_resource_response_v1_t *v, uint64_t received_at) {
  size_t i, selected = SIZE_MAX, free_slot = SIZE_MAX;
  size_t oldest_slot = SIZE_MAX;
  uint64_t oldest = UINT64_MAX;
  for (i = 0U; i < m->cache_capacity; ++i) {
    resource_cache_t *c = &m->cache[i];
    if (c->active && memcmp(c->entry.device_id, v->source_device_id,
        UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) { selected = i; break; }
    if (cache_expired(c, received_at)) {
      if (free_slot == SIZE_MAX) free_slot = i;
      continue;
    }
    if (c->entry.observed_at_ns < oldest) {
      oldest = c->entry.observed_at_ns;
      oldest_slot = i;
    }
  }
  if (selected == SIZE_MAX)
    selected = free_slot != SIZE_MAX ? free_slot : oldest_slot;
  if (selected == SIZE_MAX) return;
  resource_cache_t *c = &m->cache[selected]; memset(c, 0, sizeof(*c)); c->active = 1U;
  c->entry.struct_size = sizeof(c->entry); c->entry.abi_version = UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1;
  c->entry.availability = UIM_CORE_RESOURCE_AVAILABILITY_LAST_CONFIRMED_V1;
  memcpy(c->entry.device_id, v->source_device_id, UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  c->entry.session_generation = v->source_session_generation;
  c->entry.observed_at_ns = received_at;
  set_expiry(received_at, m->cache_ttl_ns, &c->entry.expires_at_ns);
  c->entry.snapshot = v->snapshot;
}

static void encode_snapshot(unsigned char *p, const uim_core_resource_snapshot_v1_t *s) {
  write_u32(p, s->runtime_state); p += 4;
  write_u64(p, s->time_domain_id); p += 8; write_u64(p, s->epoch_id); p += 8;
  write_u64(p, s->observed_at_ns); p += 8; write_u64(p, s->memory_budget_bytes); p += 8;
  write_u64(p, s->memory_committed_bytes); p += 8; write_u64(p, s->memory_available_bytes); p += 8;
  write_u64(p, s->operation_capacity); p += 8; write_u64(p, s->active_operations); p += 8;
  write_u64(p, s->completion_capacity); p += 8; write_u64(p, s->reserved_completion_slots); p += 8;
  write_u64(p, s->capability_capacity); p += 8; write_u64(p, s->capability_count);
}
static int decode_snapshot(const unsigned char *p, uim_core_resource_snapshot_v1_t *s) {
  memset(s, 0, sizeof(*s)); s->struct_size = sizeof(*s); s->abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
  s->runtime_state = read_u32(p); p += 4; s->time_domain_id = read_u64(p); p += 8;
  s->epoch_id = read_u64(p); p += 8; s->observed_at_ns = read_u64(p); p += 8;
  s->memory_budget_bytes = read_u64(p); p += 8; s->memory_committed_bytes = read_u64(p); p += 8;
  s->memory_available_bytes = read_u64(p); p += 8; s->operation_capacity = read_u64(p); p += 8;
  s->active_operations = read_u64(p); p += 8; s->completion_capacity = read_u64(p); p += 8;
  s->reserved_completion_slots = read_u64(p); p += 8; s->capability_capacity = read_u64(p); p += 8;
  s->capability_count = read_u64(p);
  return valid_snapshot(s);
}

static uim_status_t send_query_result(uim_core_runtime_t *r,
    const uint8_t *peer, uint64_t request_id, uint64_t requester_generation,
    uint64_t source_generation, uint64_t now_ns, uint32_t status) {
  unsigned char p[RESOURCE_RESULT_SIZE_V1]; uim_core_resource_snapshot_v1_t snap;
  uim_time_point_v1_t now; uim_status_t s;
  memset(p, 0, sizeof(p)); write_u32(p, RESOURCE_PROTOCOL_V1);
  write_u64(p + 4U, request_id); write_u64(p + 12U, requester_generation);
  write_u32(p + 20U, status); write_u64(p + 24U, source_generation);
  if (status == UIM_CORE_RESOURCE_STATUS_OK) {
    memset(&now, 0, sizeof(now)); now.struct_size = sizeof(now);
    now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1; now.time_domain_id = r->domain;
    now.epoch_id = r->epoch; now.nanoseconds = now_ns;
    memset(&snap, 0, sizeof(snap)); snap.struct_size = sizeof(snap);
    snap.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
    s = uim_resource_snapshot(r, &now, &snap);
    if (s != UIM_OK) { write_u32(p + 20U, UIM_CORE_RESOURCE_STATUS_UNAVAILABLE); }
    else encode_snapshot(p + 32U, &snap);
  }
  return send_peer(r, peer, UIM_CORE_MESSAGE_TYPE_RESOURCE_RESULT_V1, p,
      sizeof(p), now_ns);
}

uim_status_t uim_resource_handle(uim_core_runtime_t *r,
    uim_resource_manager_t *m, const uim_identity_message_info_t *msg,
    uint64_t source_session, uint64_t now_ns, int *handled) {
  if (r == NULL || msg == NULL || handled == NULL) return UIM_ERR_INVALID_ARGUMENT;
  *handled = 1;
  if (msg->message_type == UIM_CORE_MESSAGE_TYPE_RESOURCE_QUERY_V1) {
    uint64_t request, requester_generation; uint32_t version, status;
    if (m == NULL) return UIM_ERR_INVALID_STATE;
    if (msg->payload_size != RESOURCE_QUERY_SIZE_V1) return UIM_ERR_INVALID_ARGUMENT;
    version = read_u32(msg->payload); request = read_u64(msg->payload + 4U);
    requester_generation = read_u64(msg->payload + 12U);
    if (version != RESOURCE_PROTOCOL_V1 || request == 0U ||
        requester_generation == 0U || requester_generation != source_session)
      return UIM_ERR_INVALID_ARGUMENT;
    status = allowed_peer(m, msg->source_device_id)
        ? UIM_CORE_RESOURCE_STATUS_OK : UIM_CORE_RESOURCE_STATUS_DENIED;
    return send_query_result(r, msg->source_device_id, request,
        requester_generation, r->message_session_generation, now_ns, status);
  }
  if (msg->message_type == UIM_CORE_MESSAGE_TYPE_RESOURCE_RESULT_V1) {
    uint64_t request, requester_generation, source_generation; uint32_t version, status;
    size_t i; resource_pending_t *pending = NULL; uim_core_resource_response_v1_t response;
    if (m == NULL) return UIM_ERR_INVALID_STATE;
    if (msg->payload_size != RESOURCE_RESULT_SIZE_V1) return UIM_ERR_INVALID_ARGUMENT;
    version = read_u32(msg->payload); request = read_u64(msg->payload + 4U);
    requester_generation = read_u64(msg->payload + 12U);
    status = read_u32(msg->payload + 20U); source_generation = read_u64(msg->payload + 24U);
    if (version != RESOURCE_PROTOCOL_V1 || request == 0U ||
        requester_generation != r->message_session_generation ||
        source_generation != source_session ||
        status > UIM_CORE_RESOURCE_STATUS_UNAVAILABLE) return UIM_OK;
    for (i = 0U; i < m->in_flight_capacity; ++i)
      if (m->pending[i].active && m->pending[i].request_id == request &&
          memcmp(m->pending[i].peer_id, msg->source_device_id,
                 UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) { pending = &m->pending[i]; break; }
    if (pending == NULL) return UIM_OK;
    if (!allowed_peer(m, msg->source_device_id)) return UIM_OK;
    make_response(&response, status, msg->source_device_id, source_generation, request);
    if (status == UIM_CORE_RESOURCE_STATUS_OK &&
        !decode_snapshot(msg->payload + 32U, &response.snapshot))
      return UIM_ERR_INVALID_ARGUMENT;
    if (status != UIM_CORE_RESOURCE_STATUS_OK &&
        !all_zero(msg->payload + 32U, RESOURCE_RESULT_SIZE_V1 - 32U))
      return UIM_ERR_INVALID_ARGUMENT;
    if (m->response_count >= m->response_capacity) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
    if (status == UIM_CORE_RESOURCE_STATUS_OK) cache_insert(m, &response, now_ns);
    if (queue_response(m, &response) != UIM_OK) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
    memset(pending, 0, sizeof(*pending)); return UIM_OK;
  }
  *handled = 0; return UIM_OK;
}

uim_status_t uim_resource_query(uim_core_runtime_t *r, uim_resource_manager_t *m,
    const uint8_t *peer, const uim_time_point_v1_t *now, uint64_t *out_id) {
  size_t i, slot = SIZE_MAX; uim_core_state_t state; unsigned char p[RESOURCE_QUERY_SIZE_V1];
  uint64_t request; uim_status_t s;
  if (r == NULL || m == NULL || peer == NULL || now == NULL || out_id == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (all_zero(peer, UIM_CORE_IDENTITY_DEVICE_ID_BYTES)) return UIM_ERR_INVALID_ARGUMENT;
  { uim_status_t time_status = validate_local_time(r, now);
    if (time_status != UIM_OK) return time_status; }
  if (uim_core_get_state(r->core, &state) != UIM_OK || state != UIM_STATE_RUNNING ||
      r->quiescing || r->message_session_generation == 0U) return UIM_ERR_INVALID_STATE;
  if (!allowed_peer(m, peer)) return UIM_CORE_RESOURCE_ERR_ACCESS_DENIED;
  if (m->request_exhausted) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (m->response_count + active_pending(m) >= m->response_capacity)
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  for (i = 0U; i < m->in_flight_capacity; ++i) if (!m->pending[i].active) { slot = i; break; }
  if (slot == SIZE_MAX) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  request = m->next_request_id;
  m->pending[slot].active = 1U; m->pending[slot].request_id = request;
  m->pending[slot].requester_generation = r->message_session_generation;
  set_expiry(now->nanoseconds, m->request_timeout_ns, &m->pending[slot].deadline_ns);
  memcpy(m->pending[slot].peer_id, peer, UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  write_u32(p, RESOURCE_PROTOCOL_V1); write_u64(p + 4U, request);
  write_u64(p + 12U, r->message_session_generation);
  s = send_peer(r, peer, UIM_CORE_MESSAGE_TYPE_RESOURCE_QUERY_V1, p,
      sizeof(p), now->nanoseconds);
  if (s != UIM_OK) { memset(&m->pending[slot], 0, sizeof(m->pending[slot])); return s; }
  *out_id = request;
  if (request == UINT64_MAX) m->request_exhausted = 1U;
  else ++m->next_request_id;
  return UIM_OK;
}

uim_status_t uim_resource_poll(uim_resource_manager_t *m, uint64_t now) {
  size_t i;
  if (m == NULL) return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < m->in_flight_capacity; ++i) {
    resource_pending_t *p = &m->pending[i]; uim_core_resource_response_v1_t response;
    if (!p->active || p->deadline_ns > now) continue;
    make_response(&response, UIM_CORE_RESOURCE_STATUS_TIMEOUT, p->peer_id, 0U, p->request_id);
    if (queue_response(m, &response) != UIM_OK) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
    memset(p, 0, sizeof(*p));
  }
  return UIM_OK;
}
int uim_resource_next_deadline(const uim_resource_manager_t *m, uint64_t *out) {
  size_t i; int found = 0;
  if (m == NULL || out == NULL) return 0;
  for (i = 0U; i < m->in_flight_capacity; ++i)
    if (m->pending[i].active && (!found || m->pending[i].deadline_ns < *out)) {
      *out = m->pending[i].deadline_ns; found = 1;
    }
  return found;
}
uim_status_t uim_resource_quiesce(uim_core_runtime_t *r, uim_resource_manager_t *m) {
  size_t i;
  if (r == NULL || m == NULL) return UIM_ERR_INVALID_STATE;
  for (i = 0U; i < m->in_flight_capacity; ++i) {
    resource_pending_t *p = &m->pending[i]; uim_core_resource_response_v1_t response;
    if (!p->active) continue;
    make_response(&response, UIM_CORE_RESOURCE_STATUS_TIMEOUT, p->peer_id, 0U, p->request_id);
    if (queue_response(m, &response) != UIM_OK) return UIM_ERR_BUSY;
    memset(p, 0, sizeof(*p));
  }
  return UIM_OK;
}

uim_status_t uim_resource_response_next(uim_resource_manager_t *m,
    uim_core_resource_response_v1_t *out) {
  uim_core_resource_response_v1_t v;
  if (m == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) || out->abi_version != UIM_CORE_RESOURCE_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out->reserved0 != 0U || !zeros64(out->reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
  if (m->response_count == 0U) return UIM_CORE_RUNTIME_ERR_EMPTY;
  v = m->responses[m->response_head]; memset(&m->responses[m->response_head], 0, sizeof(*out));
  m->response_head = (m->response_head + 1U) % m->response_capacity; --m->response_count;
  *out = v; return UIM_OK;
}
uim_status_t uim_resource_cache_count(const uim_core_runtime_t *r,
    const uim_resource_manager_t *m, const uim_time_point_v1_t *now, uint64_t *out) {
  size_t i; uint64_t n = 0U;
  if (r == NULL || m == NULL || now == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  { uim_status_t time_status = validate_local_time(r, now);
    if (time_status != UIM_OK) return time_status; }
  for (i = 0U; i < m->cache_capacity; ++i) if (!cache_expired(&m->cache[i], now->nanoseconds)) ++n;
  *out = n; return UIM_OK;
}
uim_status_t uim_resource_cache_at(const uim_core_runtime_t *r,
    const uim_resource_manager_t *m, const uim_time_point_v1_t *now,
    uint64_t index, uim_core_resource_cache_entry_v1_t *out) {
  size_t i; uint64_t n = 0U;
  if (r == NULL || m == NULL || now == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) || out->abi_version != UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out->reserved0 != 0U || !zeros64(out->reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
  { uim_status_t time_status = validate_local_time(r, now);
    if (time_status != UIM_OK) return time_status; }
  for (i = 0U; i < m->cache_capacity; ++i) {
    if (cache_expired(&m->cache[i], now->nanoseconds)) continue;
    if (n++ == index) { *out = m->cache[i].entry; return UIM_OK; }
  }
  return UIM_CORE_RESOURCE_ERR_NOT_FOUND;
}

uim_status_t uim_resource_preflight_close(const uim_resource_manager_t *m) {
  if (m == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (m->response_count != 0U || active_pending(m) != 0U) return UIM_ERR_BUSY;
  return UIM_OK;
}
uim_status_t uim_resource_close(uim_resource_manager_t **inout) {
  uim_resource_manager_t *m; uim_pool_t *pool; void *storage; uim_status_t s; size_t i;
  if (inout == NULL || *inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  m = *inout; if (uim_resource_preflight_close(m) != UIM_OK) return UIM_ERR_BUSY;
  for (i = 0U; i < m->cache_capacity; ++i) memset(&m->cache[i], 0, sizeof(m->cache[i]));
  pool = m->pool; storage = m; s = uim_pool_release(pool, &storage);
  if (s != UIM_OK) return s; *inout = NULL; return map_pool(uim_pool_close(&pool));
}
