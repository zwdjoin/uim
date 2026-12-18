#include "routing_internal.h"

#include "core_runtime_internal.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

#define ROUTE_FRAME_HEADER 56U
#define ROUTE_IDENTITY_OVERHEAD UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1
#define ROUTE_CONTROL_HEADER 12U
#define ROUTED_APPLICATION_HEADER_SIZE 20U
#define ROUTE_PROOF_PAYLOAD_SIZE 48U
#define ROUTE_SUBTYPE_DISCOVERY 1U
#define ROUTE_SUBTYPE_DATA 2U
#define ROUTE_SUBTYPE_REPLY 3U
#define ROUTE_PROOF_TYPE UINT32_C(0x7fff0013)
#define ROUTE_MAX_FRAME UIM_CORE_MESSAGE_MAX_FRAME_V1

typedef struct route_entry {
  struct route_entry *next;
  uint8_t destination_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t next_hop;
  uint64_t expires_at_ns;
} route_entry_t;

typedef struct discovery_entry {
  struct discovery_entry *next;
  uint8_t origin_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t origin_session;
  uint64_t origin_sequence;
  uint8_t target_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t previous_hop;
  uint64_t expires_at_ns;
  unsigned char origin_request;
  unsigned char reply_queued;
  unsigned char reply_attempts;
} discovery_entry_t;

typedef struct seen_entry {
  struct seen_entry *next;
  uint8_t origin_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t origin_session;
  uint64_t origin_sequence;
  uint64_t expires_at_ns;
  unsigned char local_origin;
  unsigned char frame_digest[32];
} seen_entry_t;

typedef struct pending_entry {
  struct pending_entry *next;
  uint8_t origin_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t destination_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t origin_session;
  uint64_t origin_sequence;
  uint64_t previous_hop;
  uint64_t expires_at_ns;
  uint32_t inner_size;
  uint32_t neighbor_cursor;
  uint8_t subtype;
  uint8_t ttl;
  unsigned char origin_request;
  unsigned char wait_reply;
  unsigned char inner_frame[ROUTE_MAX_FRAME];
} pending_entry_t;

struct uim_core_routing_manager {
  uim_pool_t *manager_pool;
  uim_pool_t *route_pool;
  uim_pool_t *discovery_pool;
  uim_pool_t *seen_pool;
  uim_pool_t *pending_pool;
  uim_core_runtime_t *owner;
  route_entry_t *routes;
  discovery_entry_t *discoveries;
  seen_entry_t *seen;
  pending_entry_t *pending;
  size_t route_count;
  size_t discovery_count;
  size_t seen_count;
  size_t pending_count;
  size_t route_capacity;
  size_t discovery_capacity;
  size_t seen_capacity;
  size_t pending_capacity;
  uint8_t max_hops;
  uint64_t route_lease_ns;
  uint64_t pending_timeout_ns;
  uint64_t last_now_ns;
  unsigned char has_now;
  uim_core_routing_metrics_v1_t metrics;
};

static uint32_t read_u32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
         ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static uint64_t read_u64(const unsigned char *p) {
  uint64_t value = 0U;
  size_t i;
  for (i = 0U; i < 8U; ++i) value = (value << 8U) | p[i];
  return value;
}

static int bytes_nonzero(const unsigned char *bytes, size_t size) {
  unsigned char value = 0U;
  size_t i;
  for (i = 0U; i < size; ++i) value |= bytes[i];
  return value != 0U;
}

static int digest_frame(const unsigned char *frame, size_t frame_size,
                        unsigned char out[32]) {
  unsigned int digest_size = 0U;
  return frame != NULL && frame_size != 0U && out != NULL &&
      EVP_Digest(frame, frame_size, out, &digest_size, EVP_sha256(), NULL) == 1 &&
      digest_size == 32U;
}

static void write_u32(unsigned char *p, uint32_t value) {
  p[0] = (unsigned char)(value >> 24U);
  p[1] = (unsigned char)(value >> 16U);
  p[2] = (unsigned char)(value >> 8U);
  p[3] = (unsigned char)value;
}

static void write_u64(unsigned char *p, uint64_t value) {
  size_t i;
  for (i = 0U; i < 8U; ++i)
    p[7U - i] = (unsigned char)(value >> (i * 8U));
}

static void add_saturating(uint64_t *value, uint64_t amount) {
  *value = amount > UINT64_MAX - *value ? UINT64_MAX : *value + amount;
}

static int expired(uint64_t expires_at_ns, uint64_t now_ns) {
  return expires_at_ns <= now_ns;
}

static uim_status_t pool_open(uim_core_t *core, size_t capacity,
                              size_t object_size, uim_pool_t **out_pool) {
  const uim_pool_config_t config = {capacity, object_size, _Alignof(max_align_t)};
  return uim_pool_open(core, &config, out_pool);
}

static uim_status_t pool_take(uim_pool_t *pool, void **out) {
  return uim_pool_take(pool, out);
}

static uim_status_t pool_release(uim_pool_t *pool, void **object) {
  return uim_pool_release(pool, object);
}

static void list_remove_route(uim_core_routing_manager_t *manager,
                              route_entry_t *entry) {
  route_entry_t **cursor = &manager->routes;
  while (*cursor != NULL && *cursor != entry) cursor = &(*cursor)->next;
  if (*cursor == entry) {
    *cursor = entry->next;
    --manager->route_count;
    (void)pool_release(manager->route_pool, (void **)&entry);
  }
}

static void list_remove_discovery(uim_core_routing_manager_t *manager,
                                  discovery_entry_t *entry) {
  discovery_entry_t **cursor = &manager->discoveries;
  while (*cursor != NULL && *cursor != entry) cursor = &(*cursor)->next;
  if (*cursor == entry) {
    *cursor = entry->next;
    --manager->discovery_count;
    (void)pool_release(manager->discovery_pool, (void **)&entry);
  }
}

static void list_remove_seen(uim_core_routing_manager_t *manager,
                             seen_entry_t *entry) {
  seen_entry_t **cursor = &manager->seen;
  while (*cursor != NULL && *cursor != entry) cursor = &(*cursor)->next;
  if (*cursor == entry) {
    *cursor = entry->next;
    --manager->seen_count;
    (void)pool_release(manager->seen_pool, (void **)&entry);
  }
}

static void list_remove_pending(uim_core_routing_manager_t *manager,
                               pending_entry_t *entry) {
  pending_entry_t **cursor = &manager->pending;
  while (*cursor != NULL && *cursor != entry) cursor = &(*cursor)->next;
  if (*cursor == entry) {
    *cursor = entry->next;
    --manager->pending_count;
    OPENSSL_cleanse(entry->inner_frame, sizeof(entry->inner_frame));
    (void)pool_release(manager->pending_pool, (void **)&entry);
  }
}

static discovery_entry_t *find_discovery(
    uim_core_routing_manager_t *, const uint8_t[16], uint64_t, uint64_t);

static void reset_reply_pending(uim_core_routing_manager_t *manager,
                               const pending_entry_t *entry) {
  discovery_entry_t *discovery;
  if (entry == NULL || !entry->wait_reply)
    return;
  discovery = find_discovery(manager, entry->origin_id,
      entry->origin_session, entry->origin_sequence);
  if (discovery != NULL && discovery->reply_attempts < 2U)
    discovery->reply_queued = 0U;
}

static route_entry_t *find_route(uim_core_routing_manager_t *manager,
                                 const uint8_t destination_device_id[16],
                                 uint64_t now_ns) {
  route_entry_t *entry = manager->routes;
  while (entry != NULL) {
    route_entry_t *next = entry->next;
    if (expired(entry->expires_at_ns, now_ns))
      list_remove_route(manager, entry);
    else if (memcmp(entry->destination_device_id, destination_device_id, 16U) == 0)
      return entry;
    entry = next;
  }
  return NULL;
}

static discovery_entry_t *find_discovery(
    uim_core_routing_manager_t *manager, const uint8_t origin_id[16],
    uint64_t origin_session, uint64_t origin_sequence) {
  discovery_entry_t *entry;
  for (entry = manager->discoveries; entry != NULL; entry = entry->next)
    if (entry->origin_session == origin_session &&
        entry->origin_sequence == origin_sequence &&
        memcmp(entry->origin_id, origin_id, 16U) == 0)
      return entry;
  return NULL;
}

static seen_entry_t *find_seen(uim_core_routing_manager_t *manager,
                               const uint8_t origin_id[16],
                               uint64_t origin_session,
                               uint64_t origin_sequence,
                               uint64_t now_ns) {
  seen_entry_t *entry = manager->seen;
  while (entry != NULL) {
    seen_entry_t *next = entry->next;
    if (expired(entry->expires_at_ns, now_ns))
      list_remove_seen(manager, entry);
    else if (entry->origin_session == origin_session &&
             entry->origin_sequence == origin_sequence &&
             memcmp(entry->origin_id, origin_id, 16U) == 0)
      return entry;
    entry = next;
  }
  return NULL;
}

static uim_status_t install_route(uim_core_routing_manager_t *manager,
                                  const uint8_t destination_device_id[16],
                                  uint64_t next_hop,
                                  uint64_t now_ns) {
  route_entry_t *entry = NULL;
  if (destination_device_id == NULL || next_hop == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (manager->route_lease_ns > UINT64_MAX - now_ns)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  entry = find_route(manager, destination_device_id, now_ns);
  if (entry == NULL) {
    if (manager->route_count >= manager->route_capacity ||
        pool_take(manager->route_pool, (void **)&entry) != UIM_OK) {
      add_saturating(&manager->metrics.capacity_dropped, 1U);
      return UIM_ERR_BUSY;
    }
    memset(entry, 0, sizeof(*entry));
    entry->next = manager->routes;
    manager->routes = entry;
    ++manager->route_count;
  }
  memcpy(entry->destination_device_id, destination_device_id, 16U);
  entry->next_hop = next_hop;
  entry->expires_at_ns = now_ns + manager->route_lease_ns;
  return UIM_OK;
}

static uim_status_t allocate_discovery(
    uim_core_routing_manager_t *manager, const uint8_t origin_id[16],
    uint64_t origin_session, uint64_t origin_sequence,
    const uint8_t target_device_id[16], uint64_t previous_hop,
    uint64_t now_ns, int origin_request, discovery_entry_t **out) {
  discovery_entry_t *entry = NULL;
  if (manager->pending_timeout_ns > UINT64_MAX - now_ns)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (manager->discovery_count >= manager->discovery_capacity ||
      pool_take(manager->discovery_pool, (void **)&entry) != UIM_OK) {
    add_saturating(&manager->metrics.capacity_dropped, 1U);
    return UIM_ERR_BUSY;
  }
  memset(entry, 0, sizeof(*entry));
  memcpy(entry->origin_id, origin_id, 16U);
  entry->origin_session = origin_session;
  entry->origin_sequence = origin_sequence;
  memcpy(entry->target_device_id, target_device_id, 16U);
  entry->previous_hop = previous_hop;
  entry->expires_at_ns = now_ns + manager->pending_timeout_ns;
  entry->origin_request = (unsigned char)(origin_request != 0);
  entry->next = manager->discoveries;
  manager->discoveries = entry;
  ++manager->discovery_count;
  *out = entry;
  return UIM_OK;
}

static uim_status_t allocate_seen(uim_core_routing_manager_t *manager,
                                  const uint8_t origin_id[16],
                                  uint64_t origin_session,
                                  uint64_t origin_sequence, uint64_t now_ns,
                                  seen_entry_t **out) {
  seen_entry_t *entry = NULL;
  if (manager->pending_timeout_ns > (UINT64_MAX - now_ns) / 2U)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (manager->seen_count >= manager->seen_capacity ||
      pool_take(manager->seen_pool, (void **)&entry) != UIM_OK) {
    add_saturating(&manager->metrics.capacity_dropped, 1U);
    return UIM_ERR_BUSY;
  }
  memset(entry, 0, sizeof(*entry));
  memcpy(entry->origin_id, origin_id, 16U);
  entry->origin_session = origin_session;
  entry->origin_sequence = origin_sequence;
  entry->expires_at_ns = now_ns + manager->pending_timeout_ns * 2U;
  entry->next = manager->seen;
  manager->seen = entry;
  ++manager->seen_count;
  *out = entry;
  return UIM_OK;
}

static uim_status_t allocate_pending(uim_core_routing_manager_t *manager,
                                    pending_entry_t **out) {
  pending_entry_t *entry = NULL;
  if (manager->pending_count >= manager->pending_capacity ||
      pool_take(manager->pending_pool, (void **)&entry) != UIM_OK) {
    add_saturating(&manager->metrics.capacity_dropped, 1U);
    return UIM_ERR_BUSY;
  }
  memset(entry, 0, sizeof(*entry));
  {
    pending_entry_t **tail = &manager->pending;
    while (*tail != NULL) tail = &(*tail)->next;
    *tail = entry;
  }
  ++manager->pending_count;
  add_saturating(&manager->metrics.pending_queued, 1U);
  *out = entry;
  return UIM_OK;
}

static void move_pending_to_tail(uim_core_routing_manager_t *manager,
                                 pending_entry_t *entry) {
  pending_entry_t **cursor;
  if (entry->next == NULL) return;
  cursor = &manager->pending;
  while (*cursor != NULL && *cursor != entry) cursor = &(*cursor)->next;
  if (*cursor != entry) return;
  *cursor = entry->next;
  entry->next = NULL;
  cursor = &manager->pending;
  while (*cursor != NULL) cursor = &(*cursor)->next;
  *cursor = entry;
}

static uim_status_t decode_frame(const unsigned char *frame, size_t size,
                                 uint64_t *source, uint64_t *destination,
                                 uint64_t *session, uint64_t *sequence,
                                 const unsigned char **envelope,
                                 size_t *envelope_size) {
  uint32_t payload_size;
  if (frame == NULL || size < ROUTE_FRAME_HEADER ||
      size > ROUTE_MAX_FRAME || memcmp(frame, "UIM1", 4U) != 0 ||
      frame[4] != 0U || frame[5] != UIM_CORE_MESSAGE_WIRE_VERSION_1 ||
      frame[6] != 0U || frame[7] != UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 ||
      read_u32(frame + 12U) != 0U || read_u32(frame + 52U) != 0U ||
      read_u32(frame + 8U) != UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  payload_size = read_u32(frame + 48U);
  if (payload_size != size - ROUTE_FRAME_HEADER ||
      payload_size > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  *source = read_u64(frame + 16U);
  *destination = read_u64(frame + 24U);
  *session = read_u64(frame + 32U);
  *sequence = read_u64(frame + 40U);
  *envelope = frame + ROUTE_FRAME_HEADER;
  *envelope_size = payload_size;
  return UIM_OK;
}

uim_status_t uim_routing_unwrap_application(
    const uim_identity_message_info_t *wire,
    uint8_t out_destination_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    uim_identity_message_info_t *out_application) {
  uim_identity_message_info_t application;
  uint32_t message_type;
  if (wire == NULL || out_destination_device_id == NULL ||
      out_application == NULL ||
      wire->message_type != UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1 ||
      wire->payload == NULL ||
      wire->payload_size < ROUTED_APPLICATION_HEADER_SIZE)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!bytes_nonzero(wire->payload, UIM_CORE_IDENTITY_DEVICE_ID_BYTES))
    return UIM_ERR_INVALID_ARGUMENT;
  message_type = read_u32(wire->payload + 16U);
  if (message_type == 0U ||
      message_type == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
      message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 ||
      message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 ||
      message_type == ROUTE_PROOF_TYPE ||
      message_type == UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  application = *wire;
  application.message_type = message_type;
  application.payload = wire->payload + ROUTED_APPLICATION_HEADER_SIZE;
  application.payload_size = wire->payload_size - ROUTED_APPLICATION_HEADER_SIZE;
  memcpy(out_destination_device_id, wire->payload,
         UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  *out_application = application;
  return UIM_OK;
}

static uim_status_t decode_transit(const uim_identity_message_info_t *message,
                                   uint8_t *subtype, uint8_t *ttl,
                                   const unsigned char **inner,
                                   size_t *inner_size) {
  uint32_t size;
  if (message->message_type != UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 ||
      message->payload_size < ROUTE_CONTROL_HEADER ||
      memcmp(message->payload, "URT1", 4U) != 0 ||
      message->payload[6] != 0U || message->payload[7] != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  *subtype = message->payload[4];
  *ttl = message->payload[5];
  size = read_u32(message->payload + 8U);
  if ((*subtype != ROUTE_SUBTYPE_DISCOVERY &&
       *subtype != ROUTE_SUBTYPE_DATA && *subtype != ROUTE_SUBTYPE_REPLY) ||
      *ttl == 0U || size != message->payload_size - ROUTE_CONTROL_HEADER ||
      size == 0U || size > ROUTE_MAX_FRAME)
    return UIM_ERR_INVALID_ARGUMENT;
  *inner = message->payload + ROUTE_CONTROL_HEADER;
  *inner_size = size;
  return UIM_OK;
}

static uim_status_t make_transit_payload(uint8_t subtype, uint8_t ttl,
                                         const unsigned char *frame,
                                         size_t frame_size,
                                         unsigned char *out,
                                         size_t capacity,
                                         size_t *out_size) {
  if (frame == NULL || out == NULL || out_size == NULL || ttl == 0U ||
      frame_size > UINT32_MAX || frame_size > capacity - ROUTE_CONTROL_HEADER)
    return UIM_ERR_INVALID_ARGUMENT;
  memcpy(out, "URT1", 4U);
  out[4] = subtype;
  out[5] = ttl;
  out[6] = 0U;
  out[7] = 0U;
  write_u32(out + 8U, (uint32_t)frame_size);
  memcpy(out + ROUTE_CONTROL_HEADER, frame, frame_size);
  *out_size = ROUTE_CONTROL_HEADER + frame_size;
  return UIM_OK;
}

static uim_status_t queue_transit(uim_core_runtime_t *runtime,
                                  uint64_t next_hop, uint8_t subtype,
                                  uint8_t ttl, const unsigned char *frame,
                                  size_t frame_size) {
  unsigned char payload[ROUTE_CONTROL_HEADER + ROUTE_MAX_FRAME];
  size_t payload_size = 0U;
  uim_core_message_id_v1_t id;
  uim_status_t status = make_transit_payload(subtype, ttl, frame, frame_size,
      payload, sizeof(payload), &payload_size);
  if (status == UIM_OK) {
    memset(&id, 0, sizeof(id));
    status = uim_core_runtime_message_send_routing_protocol(
        runtime, next_hop, payload, (uint64_t)payload_size, &id);
  }
  OPENSSL_cleanse(payload, sizeof(payload));
  return status;
}

static uim_status_t add_route_message(uim_core_runtime_t *runtime,
                                      uim_core_routing_manager_t *manager,
                                      uint8_t subtype, uint8_t ttl,
                                      const uint8_t destination_device_id[16],
                                      const uint8_t origin_id[16],
                                      uint64_t session, uint64_t sequence,
                                      const unsigned char *frame,
                                      size_t frame_size, uint64_t previous_hop,
                                      int origin_request, uint64_t now_ns,
                                      int add_discovery) {
  pending_entry_t *pending = NULL;
  discovery_entry_t *discovery = NULL;
  seen_entry_t *seen = NULL;
  uim_status_t status;
  if (add_discovery) {
    status = allocate_seen(manager, origin_id, session, sequence, now_ns, &seen);
    if (status != UIM_OK) return status;
    status = allocate_discovery(manager, origin_id, session, sequence,
                                destination_device_id, previous_hop, now_ns,
                                origin_request, &discovery);
    if (status != UIM_OK) {
      list_remove_seen(manager, seen);
      return status;
    }
  }
  status = allocate_pending(manager, &pending);
  if (status != UIM_OK) {
    if (discovery != NULL) list_remove_discovery(manager, discovery);
    if (seen != NULL) list_remove_seen(manager, seen);
    return status;
  }
  pending->subtype = subtype;
  pending->ttl = ttl;
  memcpy(pending->destination_device_id, destination_device_id, 16U);
  pending->origin_session = session;
  pending->origin_sequence = sequence;
  pending->previous_hop = previous_hop;
  pending->origin_request = (unsigned char)(origin_request != 0);
  pending->inner_size = (uint32_t)frame_size;
  if (frame_size > sizeof(pending->inner_frame)) {
    list_remove_pending(manager, pending);
    if (discovery != NULL) list_remove_discovery(manager, discovery);
    if (seen != NULL) list_remove_seen(manager, seen);
    return UIM_ERR_INVALID_ARGUMENT;
  }
  memcpy(pending->origin_id, origin_id, 16U);
  memcpy(pending->inner_frame, frame, frame_size);
  if (manager->pending_timeout_ns > UINT64_MAX - now_ns) {
    list_remove_pending(manager, pending);
    if (discovery != NULL) list_remove_discovery(manager, discovery);
    if (seen != NULL) list_remove_seen(manager, seen);
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  }
  pending->expires_at_ns = now_ns + manager->pending_timeout_ns;
  if (origin_request) add_saturating(&manager->metrics.discovery_started, 1U);
  (void)runtime;
  return UIM_OK;
}

static uim_status_t parse_inner(uim_core_runtime_t *runtime,
                                const unsigned char *frame, size_t frame_size,
                                uint64_t now_ns, int verify_signature,
                                uint64_t *source, uint64_t *destination,
                                uint64_t *session, uint64_t *sequence,
                                uim_identity_message_info_t *info,
                                uim_identity_acceptance_t *acceptance) {
  const unsigned char *envelope = NULL;
  size_t envelope_size = 0U;
  uint8_t target_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uim_identity_message_info_t application;
  uim_status_t status = decode_frame(frame, frame_size, source, destination,
      session, sequence, &envelope, &envelope_size);
  if (status != UIM_OK ||
      *destination != UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (verify_signature == 1) {
    status = uim_identity_verify_origin(runtime->identity, *source,
        *destination, *session, *sequence, envelope, envelope_size, now_ns,
        info, acceptance);
    if (status != UIM_OK) return status;
    if (info->payload_size > UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1)
      return UIM_ERR_INVALID_ARGUMENT;
  } else if (verify_signature == 2) {
    status = uim_identity_verify_origin_retransmission(runtime->identity,
        *source, *destination, *session, *sequence, envelope, envelope_size,
        now_ns, info);
    if (status != UIM_OK) return status;
  } else {
    status = uim_identity_unpack(envelope, envelope_size, info);
    if (status != UIM_OK ||
        info->payload_size > UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1)
      return UIM_ERR_INVALID_ARGUMENT;
  }
  if (info->message_type != UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  status = uim_routing_unwrap_application(info, target_device_id, &application);
  if (status != UIM_OK ||
      application.payload_size > UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  return UIM_OK;
}

static int has_trusted_origin(const uim_identity_message_info_t *info) {
  unsigned char all_zero = 0U;
  size_t i;
  for (i = 0U; i < UIM_CORE_IDENTITY_DEVICE_ID_BYTES; ++i)
    all_zero |= info->source_device_id[i];
  return all_zero != 0U;
}

static uim_status_t send_reply(uim_core_runtime_t *runtime,
                               uim_core_routing_manager_t *manager,
                               discovery_entry_t *discovery,
                               uint64_t now_ns) {
  unsigned char proof_payload[ROUTE_PROOF_PAYLOAD_SIZE];
  unsigned char proof_frame[ROUTE_MAX_FRAME];
  size_t proof_size = 0U;
  uim_core_message_id_v1_t proof_id;
  pending_entry_t *pending = NULL;
  uim_status_t status;
  uint8_t local_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  if (discovery->previous_hop == 0U ||
      manager->route_lease_ns > UINT64_MAX - now_ns)
    return UIM_ERR_INVALID_STATE;
  if (!uim_identity_local_device_id(runtime->identity, local_device_id))
    return UIM_ERR_INVALID_STATE;
  memset(proof_payload, 0, sizeof(proof_payload));
  memcpy(proof_payload, discovery->origin_id, 16U);
  write_u64(proof_payload + 16U, discovery->origin_session);
  write_u64(proof_payload + 24U, discovery->origin_sequence);
  memcpy(proof_payload + 32U, local_device_id, sizeof(local_device_id));
  memset(&proof_id, 0, sizeof(proof_id));
  status = uim_core_runtime_message_sign_frame(runtime,
      UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1, ROUTE_PROOF_TYPE, proof_payload,
      sizeof(proof_payload), proof_frame, sizeof(proof_frame), &proof_size,
      &proof_id);
  if (status == UIM_OK)
    status = allocate_pending(manager, &pending);
  if (status == UIM_OK) {
    if (manager->pending_timeout_ns > UINT64_MAX - now_ns) {
      list_remove_pending(manager, pending);
      status = UIM_CORE_RUNTIME_ERR_EXHAUSTED;
    } else {
      pending->subtype = ROUTE_SUBTYPE_REPLY;
      pending->ttl = manager->max_hops;
      pending->previous_hop = discovery->previous_hop;
      memcpy(pending->origin_id, discovery->origin_id, 16U);
      pending->origin_session = discovery->origin_session;
      pending->origin_sequence = discovery->origin_sequence;
      pending->wait_reply = 1U;
      pending->inner_size = (uint32_t)proof_size;
      pending->expires_at_ns = now_ns + manager->pending_timeout_ns;
      memcpy(pending->inner_frame, proof_frame, proof_size);
      if (discovery->reply_attempts == 0U) {
        if (manager->pending_timeout_ns > (UINT64_MAX - now_ns) / 2U) {
          list_remove_pending(manager, pending);
          status = UIM_CORE_RUNTIME_ERR_EXHAUSTED;
        } else {
          discovery->expires_at_ns = now_ns +
              manager->pending_timeout_ns * 2U;
          discovery->reply_attempts = 1U;
        }
      } else {
        discovery->reply_attempts = 2U;
      }
      if (status == UIM_OK) discovery->reply_queued = 1U;
    }
  }
  (void)now_ns;
  OPENSSL_cleanse(proof_payload, sizeof(proof_payload));
  OPENSSL_cleanse(proof_frame, sizeof(proof_frame));
  OPENSSL_cleanse(local_device_id, sizeof(local_device_id));
  return status;
}

static uim_status_t queue_reply_pending(
    uim_core_routing_manager_t *manager, uint64_t previous_hop, uint8_t ttl,
    const unsigned char *proof_frame, size_t proof_size, uint64_t now_ns) {
  pending_entry_t *pending = NULL;
  uim_status_t status;
  if (previous_hop == 0U || ttl == 0U || proof_size > ROUTE_MAX_FRAME ||
      manager->pending_timeout_ns > UINT64_MAX - now_ns)
    return UIM_ERR_INVALID_ARGUMENT;
  status = allocate_pending(manager, &pending);
  if (status != UIM_OK) return status;
  pending->subtype = ROUTE_SUBTYPE_REPLY;
  pending->ttl = ttl;
  pending->previous_hop = previous_hop;
  pending->inner_size = (uint32_t)proof_size;
  pending->expires_at_ns = now_ns + manager->pending_timeout_ns;
  memcpy(pending->inner_frame, proof_frame, proof_size);
  return UIM_OK;
}

static uim_status_t handle_discovery_or_data(
    uim_core_runtime_t *runtime, uim_core_routing_manager_t *manager,
    uint64_t previous_hop, uint8_t subtype, uint8_t ttl,
    const unsigned char *inner, size_t inner_size, uint64_t now_ns) {
  uint64_t source, destination, session, sequence;
  uint8_t target_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t local_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uim_identity_message_info_t origin_info;
  uim_identity_message_info_t application;
  uim_identity_acceptance_t acceptance;
  seen_entry_t *seen = NULL;
  discovery_entry_t *discovery = NULL;
  route_entry_t *route;
  uim_status_t status;
  status = parse_inner(runtime, inner, inner_size, now_ns, 0, &source,
                       &destination, &session, &sequence, &origin_info,
                       &acceptance);
  if (status != UIM_OK) return status;
  status = uim_routing_unwrap_application(&origin_info, target_device_id,
                                          &application);
  if (status != UIM_OK) return status;
  if (!uim_identity_local_device_id(runtime->identity, local_device_id))
    return UIM_ERR_INVALID_STATE;
  seen = find_seen(manager, origin_info.source_device_id, session, sequence,
                   now_ns);
  if (seen != NULL &&
      memcmp(origin_info.source_device_id, local_device_id, 16U) == 0 &&
      seen->local_origin != 0U) {
    unsigned char digest[32];
    const int digest_ok = digest_frame(inner, inner_size, digest);
    const int exact_local_frame = digest_ok &&
        CRYPTO_memcmp(digest, seen->frame_digest, sizeof(digest)) == 0;
    OPENSSL_cleanse(digest, sizeof(digest));
    if (exact_local_frame) {
      add_saturating(&manager->metrics.duplicates_dropped, 1U);
      OPENSSL_cleanse(target_device_id, sizeof(target_device_id));
      OPENSSL_cleanse(local_device_id, sizeof(local_device_id));
      return UIM_OK;
    }
    /* A matching tuple alone cannot prove this is our looped-back frame.
       Continue through signature and replay verification for different bytes. */
    seen = NULL;
  }
  if (seen != NULL) {
    status = parse_inner(runtime, inner, inner_size, now_ns, 2, &source,
                         &destination, &session, &sequence, &origin_info,
                         &acceptance);
    if (status != UIM_OK) return status;
    status = uim_routing_unwrap_application(&origin_info, target_device_id,
                                            &application);
    if (status != UIM_OK) return status;
    add_saturating(&manager->metrics.duplicates_dropped, 1U);
    if (subtype == ROUTE_SUBTYPE_DISCOVERY &&
        memcmp(target_device_id, local_device_id, 16U) == 0) {
      discovery = find_discovery(manager, origin_info.source_device_id,
                                 session, sequence);
      if (discovery != NULL && !discovery->reply_queued &&
          discovery->reply_attempts < 2U &&
          memcmp(discovery->target_device_id, target_device_id, 16U) == 0)
        return send_reply(runtime, manager, discovery, now_ns);
    }
    return UIM_OK;
  }
  status = parse_inner(runtime, inner, inner_size, now_ns, 1, &source,
                       &destination, &session, &sequence, &origin_info,
                       &acceptance);
  if (status != UIM_OK) return status;
  if (!has_trusted_origin(&origin_info))
    return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  status = uim_routing_unwrap_application(&origin_info, target_device_id,
                                          &application);
  if (status != UIM_OK) return status;
  status = allocate_seen(manager, origin_info.source_device_id, session,
                         sequence, now_ns, &seen);
  if (status != UIM_OK) return status;
  if (subtype == ROUTE_SUBTYPE_DISCOVERY) {
    status = allocate_discovery(manager, origin_info.source_device_id,
                                session, sequence, target_device_id, previous_hop,
                                now_ns, 0, &discovery);
    if (status != UIM_OK) {
      list_remove_seen(manager, seen);
      return status;
    }
  }
  route = NULL;
  if (subtype == ROUTE_SUBTYPE_DATA &&
      memcmp(target_device_id, local_device_id, 16U) != 0) {
    route = find_route(manager, target_device_id, now_ns);
    if (route != NULL && route->next_hop == previous_hop) {
      list_remove_route(manager, route);
      route = NULL;
    }
    if (route == NULL) {
      status = allocate_discovery(manager, origin_info.source_device_id,
          session, sequence, target_device_id, previous_hop, now_ns, 0,
          &discovery);
      if (status != UIM_OK) {
        list_remove_seen(manager, seen);
        return status;
      }
      subtype = ROUTE_SUBTYPE_DISCOVERY;
    } else {
      add_saturating(&manager->metrics.route_hits, 1U);
    }
  }
  if (memcmp(target_device_id, local_device_id, 16U) == 0) {
    /* Install the authenticated reverse route before delivering the inner
       request. Its handler may immediately queue a routed response. */
    if (previous_hop != 0U)
      (void)install_route(manager, origin_info.source_device_id,
                          previous_hop, now_ns);
    status = uim_core_runtime_message_deliver_routed_frame(
        runtime, inner, inner_size, now_ns);
    if (status != UIM_OK) {
      if (discovery != NULL) list_remove_discovery(manager, discovery);
      list_remove_seen(manager, seen);
      return status;
    }
    if (discovery != NULL) {
      if (!discovery->reply_queued)
        status = send_reply(runtime, manager, discovery, now_ns);
    }
    if (status == UIM_OK) {
      uim_identity_commit(runtime->identity, &acceptance);
      add_saturating(&manager->metrics.messages_delivered, 1U);
    }
    return status;
  }
  if (ttl <= 1U) {
    add_saturating(&manager->metrics.ttl_dropped, 1U);
    if (discovery != NULL) list_remove_discovery(manager, discovery);
    list_remove_seen(manager, seen);
    uim_identity_commit(runtime->identity, &acceptance);
    return UIM_OK;
  }
  status = add_route_message(runtime, manager,
      subtype == ROUTE_SUBTYPE_DISCOVERY ? ROUTE_SUBTYPE_DISCOVERY
                                         : ROUTE_SUBTYPE_DATA,
      (uint8_t)(ttl - 1U), target_device_id,
      origin_info.source_device_id, session, sequence, inner, inner_size,
      previous_hop, 0, now_ns, 0);
  if (status != UIM_OK) {
    if (discovery != NULL) list_remove_discovery(manager, discovery);
    list_remove_seen(manager, seen);
  } else {
    uim_identity_commit(runtime->identity, &acceptance);
    if (subtype == ROUTE_SUBTYPE_DISCOVERY)
      add_saturating(&manager->metrics.discovery_forwarded, 1U);
  }
  OPENSSL_cleanse(local_device_id, sizeof(local_device_id));
  OPENSSL_cleanse(target_device_id, sizeof(target_device_id));
  return status;
}

static uim_status_t parse_and_verify_proof(
    uim_core_runtime_t *runtime, const unsigned char *frame, size_t frame_size,
    uint64_t now_ns, uint64_t *source, uint64_t *destination,
    uim_identity_message_info_t *proof,
    uim_identity_acceptance_t *acceptance) {
  uint64_t session, sequence;
  const unsigned char *envelope;
  size_t envelope_size;
  uim_status_t status = decode_frame(frame, frame_size, source, destination,
      &session, &sequence, &envelope, &envelope_size);
  if (status != UIM_OK) return status;
  status = uim_identity_verify_origin(runtime->identity, *source, *destination,
      session, sequence, envelope, envelope_size, now_ns, proof, acceptance);
  if (status != UIM_OK) return status;
  return *destination == UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1 &&
      proof->message_type == ROUTE_PROOF_TYPE &&
      proof->payload_size == ROUTE_PROOF_PAYLOAD_SIZE &&
      memcmp(proof->source_device_id, proof->payload + 32U, 16U) == 0
          ? UIM_OK : UIM_ERR_INVALID_ARGUMENT;
}

uim_status_t uim_routing_handle(uim_core_runtime_t *runtime,
                                uim_core_routing_manager_t *manager,
                                const uim_identity_message_info_t *message,
                                uint64_t previous_hop, uint64_t now_ns) {
  uint8_t subtype, ttl;
  const unsigned char *inner;
  size_t inner_size;
  uim_status_t status;
  if (runtime == NULL || manager == NULL || message == NULL ||
      previous_hop == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  status = decode_transit(message, &subtype, &ttl, &inner, &inner_size);
  if (status != UIM_OK) return status;
  if (ttl > manager->max_hops) {
    add_saturating(&manager->metrics.ttl_dropped, 1U);
    return UIM_OK;
  }
  if (subtype == ROUTE_SUBTYPE_REPLY) {
    uint64_t proof_source, proof_destination;
    uim_identity_message_info_t proof;
    uim_identity_acceptance_t acceptance;
    discovery_entry_t *discovery;
    status = parse_and_verify_proof(runtime, inner, inner_size, now_ns,
        &proof_source, &proof_destination, &proof, &acceptance);
    if (status != UIM_OK) return status;
    discovery = find_discovery(manager, proof.payload,
        read_u64(proof.payload + 16U), read_u64(proof.payload + 24U));
    if (discovery == NULL ||
        memcmp(discovery->target_device_id, proof.source_device_id, 16U) != 0 ||
        discovery->expires_at_ns <= now_ns)
      return UIM_OK;
    status = install_route(manager, proof.source_device_id, previous_hop,
                           now_ns);
    if (status != UIM_OK) return status;
    if (discovery->origin_request) {
      uim_identity_commit(runtime->identity, &acceptance);
      pending_entry_t *pending = manager->pending;
      while (pending != NULL) {
        pending_entry_t *next = pending->next;
        if (pending->origin_request &&
            pending->origin_session == discovery->origin_session &&
            pending->origin_sequence == discovery->origin_sequence &&
            memcmp(pending->origin_id, discovery->origin_id, 16U) == 0)
          list_remove_pending(manager, pending);
        pending = next;
      }
      list_remove_discovery(manager, discovery);
      return UIM_OK;
    }
    if (ttl <= 1U || discovery->previous_hop == 0U) {
      uim_identity_commit(runtime->identity, &acceptance);
      add_saturating(&manager->metrics.ttl_dropped, 1U);
      list_remove_discovery(manager, discovery);
      return UIM_OK;
    }
    status = queue_reply_pending(manager, discovery->previous_hop,
        (uint8_t)(ttl - 1U), inner, inner_size, now_ns);
    if (status == UIM_OK) {
      uim_identity_commit(runtime->identity, &acceptance);
      list_remove_discovery(manager, discovery);
    }
    (void)proof_source;
    (void)proof_destination;
    return status;
  }
  return handle_discovery_or_data(runtime, manager, previous_hop, subtype, ttl,
                                  inner, inner_size, now_ns);
}

static uim_status_t pending_send_one(uim_core_runtime_t *runtime,
                                     uim_core_routing_manager_t *manager,
                                     pending_entry_t *entry, uint64_t now_ns,
                                     int *out_progress) {
  if (out_progress == NULL) return UIM_ERR_INVALID_ARGUMENT;
  *out_progress = 0;
  if (expired(entry->expires_at_ns, now_ns)) {
    add_saturating(&manager->metrics.pending_expired, 1U);
    reset_reply_pending(manager, entry);
    if (entry->origin_request) {
      discovery_entry_t *discovery = find_discovery(manager, entry->origin_id,
          entry->origin_session, entry->origin_sequence);
      if (discovery != NULL) list_remove_discovery(manager, discovery);
    }
    list_remove_pending(manager, entry);
    *out_progress = 1;
    return UIM_OK;
  }
  if (entry->subtype == ROUTE_SUBTYPE_DATA) {
    route_entry_t *route = find_route(manager,
        entry->destination_device_id, now_ns);
    if (route != NULL &&
        !uim_identity_address_is_neighbor(runtime->identity, route->next_hop,
                                           now_ns)) {
      list_remove_route(manager, route);
      route = NULL;
    }
    if (route == NULL) {
      discovery_entry_t *discovery = NULL;
      seen_entry_t *seen = NULL;
      uim_status_t status = allocate_seen(manager, entry->origin_id,
          entry->origin_session, entry->origin_sequence, now_ns, &seen);
      if (status == UIM_OK)
        status = allocate_discovery(manager, entry->origin_id,
            entry->origin_session, entry->origin_sequence,
            entry->destination_device_id, 0U, now_ns, 1,
            &discovery);
      if (status != UIM_OK) {
        if (seen != NULL) list_remove_seen(manager, seen);
        add_saturating(&manager->metrics.capacity_dropped, 1U);
        move_pending_to_tail(manager, entry);
        return UIM_OK;
      }
      entry->subtype = ROUTE_SUBTYPE_DISCOVERY;
      entry->neighbor_cursor = 0U;
      entry->origin_request = 1U;
      entry->expires_at_ns = discovery->expires_at_ns;
      add_saturating(&manager->metrics.discovery_started, 1U);
    } else {
      const uim_status_t status = queue_transit(runtime, route->next_hop,
          ROUTE_SUBTYPE_DATA, entry->ttl, entry->inner_frame,
          entry->inner_size);
      if (status == UIM_OK) {
        add_saturating(&manager->metrics.messages_forwarded, 1U);
        list_remove_pending(manager, entry);
        *out_progress = 1;
        return UIM_OK;
      } else if (status != UIM_CORE_RUNTIME_ERR_QUEUE_FULL &&
                 status != UIM_ERR_BUSY)
        return status;
      move_pending_to_tail(manager, entry);
      return UIM_OK;
    }
  }
  if (entry->subtype == ROUTE_SUBTYPE_REPLY) {
    if (!uim_identity_address_is_neighbor(runtime->identity,
                                          entry->previous_hop, now_ns)) {
      reset_reply_pending(manager, entry);
      list_remove_pending(manager, entry);
      *out_progress = 1;
      return UIM_OK;
    }
    const uim_status_t status = queue_transit(runtime, entry->previous_hop,
        ROUTE_SUBTYPE_REPLY, entry->ttl, entry->inner_frame,
        entry->inner_size);
    if (status == UIM_OK) {
      list_remove_pending(manager, entry);
      *out_progress = 1;
      return UIM_OK;
    }
    else if (status != UIM_CORE_RUNTIME_ERR_QUEUE_FULL && status != UIM_ERR_BUSY) {
      reset_reply_pending(manager, entry);
      list_remove_pending(manager, entry);
      *out_progress = 1;
      return UIM_OK;
    }
    move_pending_to_tail(manager, entry);
    return UIM_OK;
  }
  {
    uim_time_point_v1_t now;
    uint64_t count = 0U, index;
    uint64_t selected_address = 0U;
    memset(&now, 0, sizeof(now));
    now.struct_size = sizeof(now);
    now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    now.time_domain_id = runtime->domain;
    now.epoch_id = runtime->epoch;
    now.nanoseconds = now_ns;
    if (uim_identity_neighbor_count(runtime->identity, &now, &count) != UIM_OK)
      return UIM_ERR_INTERNAL;
    for (index = entry->neighbor_cursor; index < count; ++index) {
      uim_core_identity_neighbor_v1_t neighbor;
      memset(&neighbor, 0, sizeof(neighbor));
      neighbor.struct_size = sizeof(neighbor);
      neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
      if (uim_identity_neighbor_at(runtime->identity, &now, index,
                                   &neighbor) != UIM_OK)
        return UIM_ERR_INTERNAL;
      entry->neighbor_cursor = (uint32_t)(index + 1U);
      if (neighbor.transport_address == entry->previous_hop) continue;
      selected_address = neighbor.transport_address;
      break;
    }
    if (selected_address == 0U) {
      if (count != 0U && entry->neighbor_cursor >= count &&
          !entry->wait_reply) {
        list_remove_pending(manager, entry);
        *out_progress = 1;
      } else
        move_pending_to_tail(manager, entry);
      return UIM_OK;
    }
    if (entry->subtype == ROUTE_SUBTYPE_DISCOVERY)
      add_saturating(&manager->metrics.discovery_forwarded, 1U);
    else
      add_saturating(&manager->metrics.messages_forwarded, 1U);
    {
      const uim_status_t status = queue_transit(runtime, selected_address,
          entry->subtype, entry->ttl, entry->inner_frame, entry->inner_size);
      if (status != UIM_OK && status != UIM_CORE_RUNTIME_ERR_QUEUE_FULL &&
          status != UIM_ERR_BUSY)
        return status;
      if (status != UIM_OK) {
        --entry->neighbor_cursor;
        move_pending_to_tail(manager, entry);
        return UIM_OK;
      }
    }
    move_pending_to_tail(manager, entry);
    *out_progress = 1;
  }
  return UIM_OK;
}

uim_status_t uim_routing_open(uim_core_runtime_t *runtime,
                              const uim_core_routing_config_v1_t *config,
                              uim_core_routing_manager_t **out_manager) {
  uim_core_routing_manager_t *manager = NULL;
  uim_pool_t *pools[5] = {NULL, NULL, NULL, NULL, NULL};
  size_t capacities[4];
  uim_status_t status;
  if (runtime == NULL || config == NULL || out_manager == NULL ||
      *out_manager != NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (config->struct_size != sizeof(*config) ||
      config->abi_version != UIM_CORE_ROUTING_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (config->reserved[0] != 0U || config->reserved[1] != 0U ||
      config->route_capacity == 0U || config->discovery_capacity == 0U ||
      config->pending_capacity == 0U || config->duplicate_capacity == 0U ||
      config->max_hops == 0U || config->max_hops > UINT8_MAX ||
      config->route_lease_ns == 0U || config->pending_timeout_ns == 0U ||
      runtime->message_max_payload <
          ROUTE_IDENTITY_OVERHEAD + ROUTE_CONTROL_HEADER +
              ROUTE_FRAME_HEADER + ROUTE_IDENTITY_OVERHEAD +
              ROUTED_APPLICATION_HEADER_SIZE +
              UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (runtime->routing != NULL || runtime->identity == NULL ||
      !runtime->messaging_configured || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (uim_core_get_state(runtime->core, &(uim_core_state_t){0}) != UIM_OK)
    return UIM_ERR_INVALID_STATE;
  if (config->route_capacity > SIZE_MAX ||
      config->discovery_capacity > SIZE_MAX ||
      config->pending_capacity > SIZE_MAX ||
      config->duplicate_capacity > SIZE_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  capacities[0] = (size_t)config->route_capacity;
  capacities[1] = (size_t)config->discovery_capacity;
  capacities[2] = (size_t)config->pending_capacity;
  capacities[3] = (size_t)config->duplicate_capacity;
  status = pool_open(runtime->core, 1U, sizeof(*manager), &pools[0]);
  if (status != UIM_OK) goto fail;
  status = pool_take(pools[0], (void **)&manager);
  if (status != UIM_OK) goto fail;
  memset(manager, 0, sizeof(*manager));
  manager->manager_pool = pools[0];
  manager->owner = runtime;
  manager->route_capacity = capacities[0];
  manager->discovery_capacity = capacities[1];
  manager->pending_capacity = capacities[2];
  manager->seen_capacity = capacities[3];
  manager->max_hops = (uint8_t)config->max_hops;
  manager->route_lease_ns = config->route_lease_ns;
  manager->pending_timeout_ns = config->pending_timeout_ns;
  status = pool_open(runtime->core, capacities[0], sizeof(route_entry_t),
                     &manager->route_pool);
  if (status != UIM_OK) goto fail;
  status = pool_open(runtime->core, capacities[1], sizeof(discovery_entry_t),
                     &manager->discovery_pool);
  if (status != UIM_OK) goto fail;
  status = pool_open(runtime->core, capacities[3], sizeof(seen_entry_t),
                     &manager->seen_pool);
  if (status != UIM_OK) goto fail;
  status = pool_open(runtime->core, capacities[2], sizeof(pending_entry_t),
                     &manager->pending_pool);
  if (status != UIM_OK) goto fail;
  manager->metrics.struct_size = sizeof(manager->metrics);
  manager->metrics.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
  *out_manager = manager;
  return UIM_OK;
fail:
  if (manager != NULL) {
    if (manager->pending_pool != NULL) (void)uim_pool_close(&manager->pending_pool);
    if (manager->seen_pool != NULL) (void)uim_pool_close(&manager->seen_pool);
    if (manager->discovery_pool != NULL) (void)uim_pool_close(&manager->discovery_pool);
    if (manager->route_pool != NULL) (void)uim_pool_close(&manager->route_pool);
    (void)pool_release(pools[0], (void **)&manager);
  }
  if (pools[0] != NULL) (void)uim_pool_close(&pools[0]);
  return status;
}

uim_status_t uim_routing_preflight_close(
    const uim_core_routing_manager_t *manager) {
  return manager == NULL || manager->pending_count == 0U
      ? UIM_OK : UIM_ERR_BUSY;
}

uim_status_t uim_routing_close(uim_core_routing_manager_t **inout) {
  uim_core_routing_manager_t *manager;
  uim_status_t status;
  if (inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  manager = *inout;
  if (manager == NULL) return UIM_OK;
  status = uim_routing_preflight_close(manager);
  if (status != UIM_OK) return status;
  while (manager->routes != NULL)
    list_remove_route(manager, manager->routes);
  while (manager->discoveries != NULL)
    list_remove_discovery(manager, manager->discoveries);
  while (manager->seen != NULL)
    list_remove_seen(manager, manager->seen);
  if (uim_pool_close(&manager->pending_pool) != UIM_OK ||
      uim_pool_close(&manager->seen_pool) != UIM_OK ||
      uim_pool_close(&manager->discovery_pool) != UIM_OK ||
      uim_pool_close(&manager->route_pool) != UIM_OK)
    return UIM_ERR_INTERNAL;
  {
    uim_pool_t *pool = manager->manager_pool;
    void *object = manager;
    if (uim_pool_release(pool, &object) != UIM_OK ||
        uim_pool_close(&pool) != UIM_OK)
      return UIM_ERR_INTERNAL;
  }
  *inout = NULL;
  return UIM_OK;
}

uim_status_t uim_routing_send(uim_core_runtime_t *runtime,
                              uim_core_routing_manager_t *manager,
                              const uint8_t destination_device_id[16],
                              uint32_t message_type,
                              const void *payload, size_t payload_size,
                              uim_core_message_id_v1_t *out_id) {
  unsigned char frame[ROUTE_MAX_FRAME];
  unsigned char application[ROUTED_APPLICATION_HEADER_SIZE +
                            UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1];
  size_t frame_size = 0U;
  uim_identity_message_info_t info;
  uim_core_message_id_v1_t id;
  uint64_t source, decoded_destination, session, sequence;
  uint64_t direct_address = 0U, direct_session = 0U;
  route_entry_t *route;
  seen_entry_t *origin_seen = NULL;
  uim_status_t status;
  if (runtime == NULL || manager == NULL || out_id == NULL ||
      destination_device_id == NULL ||
      !bytes_nonzero(destination_device_id, 16U) ||
      message_type == 0U || message_type == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
      message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 ||
      message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 ||
      message_type == UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1 ||
      message_type == ROUTE_PROOF_TYPE ||
      (payload_size != 0U && payload == NULL) ||
      payload_size > UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->has_now || runtime->faulted || runtime->quiescing)
    return UIM_ERR_INVALID_STATE;
  {
    uint8_t local_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
    if (!uim_identity_local_device_id(runtime->identity, local_id))
      return UIM_ERR_INVALID_STATE;
    if (memcmp(local_id, destination_device_id, sizeof(local_id)) == 0) {
      OPENSSL_cleanse(local_id, sizeof(local_id));
      return UIM_ERR_INVALID_ARGUMENT;
    }
    OPENSSL_cleanse(local_id, sizeof(local_id));
  }
  memset(application, 0, sizeof(application));
  memcpy(application, destination_device_id, 16U);
  write_u32(application + 16U, message_type);
  if (payload_size != 0U)
    memcpy(application + ROUTED_APPLICATION_HEADER_SIZE, payload, payload_size);
  memset(&id, 0, sizeof(id));
  status = uim_core_runtime_message_sign_frame(runtime,
      UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1,
      UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1, application,
      ROUTED_APPLICATION_HEADER_SIZE + payload_size, frame, sizeof(frame),
      &frame_size, &id);
  OPENSSL_cleanse(application, sizeof(application));
  if (status != UIM_OK) return status;
  status = parse_inner(runtime, frame, frame_size, runtime->last_now, 0,
      &source, &decoded_destination, &session, &sequence, &info,
      &(uim_identity_acceptance_t){0});
  if (status != UIM_OK ||
      decoded_destination != UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1) {
    OPENSSL_cleanse(frame, sizeof(frame));
    return status == UIM_OK ? UIM_ERR_INTERNAL : status;
  }
  if (uim_identity_resolve_peer(runtime->identity, destination_device_id,
      runtime->last_now, &direct_address, &direct_session)) {
    (void)direct_session;
    status = install_route(manager, destination_device_id, direct_address,
                           runtime->last_now);
    if (status != UIM_OK) {
      OPENSSL_cleanse(frame, sizeof(frame));
      return status;
    }
  }
  route = find_route(manager, destination_device_id, runtime->last_now);
  status = allocate_seen(manager, info.source_device_id, session, sequence,
                         runtime->last_now, &origin_seen);
  if (status != UIM_OK) {
    OPENSSL_cleanse(frame, sizeof(frame));
    return status;
  }
  if (!digest_frame(frame, frame_size, origin_seen->frame_digest)) {
    list_remove_seen(manager, origin_seen);
    OPENSSL_cleanse(frame, sizeof(frame));
    return UIM_ERR_INTERNAL;
  }
  origin_seen->local_origin = 1U;
  if (route != NULL) {
    add_saturating(&manager->metrics.route_hits, 1U);
    status = add_route_message(runtime, manager, ROUTE_SUBTYPE_DATA,
        manager->max_hops, destination_device_id,
        info.source_device_id,
        session, sequence, frame, frame_size, 0U, 0, runtime->last_now, 0);
  } else {
    discovery_entry_t *discovery = NULL;
    pending_entry_t *pending = NULL;
    status = allocate_discovery(manager, info.source_device_id,
        session, sequence, destination_device_id, 0U, runtime->last_now, 1,
        &discovery);
    if (status == UIM_OK) {
      status = allocate_pending(manager, &pending);
      if (status != UIM_OK) list_remove_discovery(manager, discovery);
    }
    if (status == UIM_OK) {
      pending->subtype = ROUTE_SUBTYPE_DISCOVERY;
      pending->ttl = manager->max_hops;
      memcpy(pending->destination_device_id, destination_device_id, 16U);
      pending->origin_session = session;
      pending->origin_sequence = sequence;
      pending->origin_request = 1U;
      pending->wait_reply = 0U;
      pending->inner_size = (uint32_t)frame_size;
      pending->expires_at_ns = discovery->expires_at_ns;
      memcpy(pending->origin_id, info.source_device_id, 16U);
      memcpy(pending->inner_frame, frame, frame_size);
      add_saturating(&manager->metrics.discovery_started, 1U);
    }
  }
  if (status != UIM_OK && origin_seen != NULL)
    list_remove_seen(manager, origin_seen);
  OPENSSL_cleanse(frame, sizeof(frame));
  if (status == UIM_OK) *out_id = id;
  return status;
}

static void include_deadline(uint64_t expires_at_ns, uint64_t now_ns,
                             int *valid, uint64_t *deadline) {
  if (expires_at_ns > now_ns && (!*valid || expires_at_ns < *deadline)) {
    *valid = 1;
    *deadline = expires_at_ns;
  }
}

uim_status_t uim_routing_poll(uim_core_runtime_t *runtime,
                              uim_core_routing_manager_t *manager,
                              uint64_t now_ns, size_t work_budget,
                              size_t *out_work_used, int *out_immediate_work,
                              int *out_next_wake_valid,
                              uint64_t *out_next_wake_ns) {
  route_entry_t *route;
  discovery_entry_t *discovery;
  seen_entry_t *seen;
  pending_entry_t *pending;
  size_t work_used = 0U, blocked_round = 0U;
  int progressed = 0, next_wake_valid = 0;
  uint64_t next_wake_ns = 0U;
  if (runtime == NULL || manager == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out_work_used == NULL || out_immediate_work == NULL ||
      out_next_wake_valid == NULL || out_next_wake_ns == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (manager->has_now && now_ns < manager->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  manager->last_now_ns = now_ns;
  manager->has_now = 1U;
  route = manager->routes;
  while (route != NULL) {
    route_entry_t *next = route->next;
    if (expired(route->expires_at_ns, now_ns)) list_remove_route(manager, route);
    else include_deadline(route->expires_at_ns, now_ns, &next_wake_valid,
                          &next_wake_ns);
    route = next;
  }
  discovery = manager->discoveries;
  while (discovery != NULL) {
    discovery_entry_t *next = discovery->next;
    if (expired(discovery->expires_at_ns, now_ns))
      list_remove_discovery(manager, discovery);
    else include_deadline(discovery->expires_at_ns, now_ns,
                          &next_wake_valid, &next_wake_ns);
    discovery = next;
  }
  seen = manager->seen;
  while (seen != NULL) {
    seen_entry_t *next = seen->next;
    if (expired(seen->expires_at_ns, now_ns)) list_remove_seen(manager, seen);
    else include_deadline(seen->expires_at_ns, now_ns, &next_wake_valid,
                          &next_wake_ns);
    seen = next;
  }
  while (manager->pending != NULL && work_used < work_budget) {
    int item_progress = 0;
    pending = manager->pending;
    {
      const uim_status_t status = pending_send_one(runtime, manager, pending,
                                                    now_ns, &item_progress);
      if (status != UIM_OK) return status;
    }
    ++work_used;
    if (item_progress) {
      progressed = 1;
      blocked_round = 0U;
    } else {
      ++blocked_round;
      if (blocked_round >= manager->pending_count) break;
    }
  }
  for (pending = manager->pending; pending != NULL; pending = pending->next)
    include_deadline(pending->expires_at_ns, now_ns, &next_wake_valid,
                     &next_wake_ns);
  *out_work_used = work_used;
  *out_immediate_work = manager->pending_count != 0U &&
      (work_budget == 0U || (progressed &&
       (work_used >= work_budget || blocked_round < manager->pending_count)));
  *out_next_wake_valid = next_wake_valid;
  *out_next_wake_ns = next_wake_valid ? next_wake_ns : 0U;
  return UIM_OK;
}

uim_status_t uim_routing_metrics(const uim_core_routing_manager_t *manager,
                                 uim_core_routing_metrics_v1_t *out) {
  uim_core_routing_metrics_v1_t value;
  if (manager == NULL || out == NULL ||
      out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_ROUTING_ABI_VERSION_1 ||
      out->reserved[0] != 0U || out->reserved[1] != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  value = manager->metrics;
  value.route_count = (uint64_t)manager->route_count;
  value.pending_count = (uint64_t)manager->pending_count;
  value.discovery_count = (uint64_t)manager->discovery_count;
  *out = value;
  return UIM_OK;
}

uint32_t uim_core_routing_abi_version(void) {
  return UIM_CORE_ROUTING_ABI_VERSION_1;
}

uim_status_t uim_core_runtime_routing_configure(
    uim_core_runtime_t *runtime, const uim_core_routing_config_v1_t *config) {
  uim_core_state_t state;
  uim_core_routing_manager_t *manager = NULL;
  uim_status_t status;
  if (runtime == NULL || config == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (runtime->faulted || runtime->routing != NULL) return UIM_ERR_INVALID_STATE;
  status = uim_core_get_state(runtime->core, &state);
  if (status != UIM_OK) return status;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  status = uim_routing_open(runtime, config, &manager);
  if (status == UIM_OK) runtime->routing = manager;
  return status;
}

uim_status_t uim_core_runtime_routed_message_send(
    uim_core_runtime_t *runtime, const uint8_t destination_device_id[16],
    uint32_t message_type,
    const void *payload, uint64_t payload_size,
    uim_core_message_id_v1_t *out_id) {
  if (payload_size > SIZE_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (runtime == NULL || runtime->routing == NULL)
    return UIM_ERR_INVALID_STATE;
  return uim_routing_send(runtime, runtime->routing, destination_device_id,
                          message_type, payload,
                          (size_t)payload_size, out_id);
}

uim_status_t uim_core_runtime_routing_metrics(
    const uim_core_runtime_t *runtime,
    uim_core_routing_metrics_v1_t *out_metrics) {
  if (runtime == NULL || runtime->routing == NULL)
    return UIM_ERR_INVALID_STATE;
  return uim_routing_metrics(runtime->routing, out_metrics);
}
