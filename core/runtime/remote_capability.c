#include "remote_capability_internal.h"

#include "core_runtime_internal.h"
#include "memory_internal.h"
#include "uim/core_routing.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define REMOTE_PROTOCOL_VERSION_V1 UINT32_C(1)
#define REMOTE_PROTOCOL_VERSION_V2 UINT32_C(2)
#define REMOTE_QUERY_REQUEST_SIZE 24U
#define REMOTE_QUERY_RESULT_HEADER_SIZE_V1 36U
#define REMOTE_QUERY_RESULT_HEADER_SIZE_V2 44U
#define REMOTE_DESCRIPTOR_WIRE_SIZE 48U
#define REMOTE_INVOKE_REQUEST_SIZE 36U
#define REMOTE_INVOKE_RESULT_SIZE_V1 40U
#define REMOTE_INVOKE_RESULT_SIZE_V2 48U
#define REMOTE_PROVIDER_REQUEST ((unsigned char)'T')

typedef enum client_request_kind {
  CLIENT_REQUEST_NONE = 0,
  CLIENT_REQUEST_QUERY = 1,
  CLIENT_REQUEST_INVOKE = 2
} client_request_kind_t;

typedef struct client_request {
  uint64_t request_id;
  uint64_t peer_generation;
  uint64_t remote_token;
  uint64_t expires_at_ns;
  uint32_t cursor;
  uint32_t operation_kind;
  uint8_t peer_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint32_t kind;
  uint32_t wire_version;
  unsigned char active;
} client_request_t;

typedef struct server_request {
  uint64_t request_id;
  uint64_t peer_generation;
  uint64_t remote_token;
  size_t dedupe_index;
  uim_operation_handle_t operation;
  uint32_t operation_kind;
  uint32_t result_code;
  uint32_t result_size;
  uint32_t response_status;
  uint8_t peer_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t result[UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1];
  uint32_t wire_version;
  unsigned char active;
  unsigned char response_sent;
  unsigned char unknown_sent;
} server_request_t;

typedef struct dedupe_entry {
  uint64_t request_id;
  uint64_t peer_generation;
  uint64_t expires_at_ns;
  uint64_t remote_token;
  uint32_t operation_kind;
  uint32_t response_status;
  uint32_t result_code;
  uint32_t result_size;
  uint8_t peer_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t result[UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1];
  uint32_t wire_version;
  unsigned char active;
  unsigned char completed;
} dedupe_entry_t;

typedef struct reference_entry {
  uint64_t session_generation;
  uint64_t remote_token;
  uint64_t expires_at_ns;
  uint64_t observed_at_ns;
  uint32_t capability_kind;
  uint32_t operation_kind_count;
  uint32_t operation_kinds[UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1];
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  unsigned char active;
} reference_entry_t;

struct uim_remote_capability_manager {
  uim_pool_t *pool;
  uim_core_runtime_t *owner;
  size_t in_flight_capacity, response_capacity, dedupe_capacity;
  size_t reference_capacity, allowed_peer_count;
  size_t response_head, response_count;
  uint64_t next_request_id, dedupe_ttl_ns;
  unsigned char request_exhausted;
  unsigned char faulted;
  client_request_t *client_requests;
  server_request_t *server_requests;
  uim_core_remote_capability_response_v1_t *responses;
  dedupe_entry_t *dedupe;
  reference_entry_t *references;
  uim_core_remote_capability_peer_v1_t *allowed_peers;
};

static int zeros64(const uint64_t *values, size_t count) {
  size_t i;
  for (i = 0U; i < count; ++i)
    if (values[i] != 0U) return 0;
  return 1;
}

static int all_zero(const uint8_t *bytes, size_t count) {
  size_t i;
  uint8_t value = 0U;
  for (i = 0U; i < count; ++i) value |= bytes[i];
  return value == 0U;
}

static int supported_observation(uint32_t capability_kind,
                                uint32_t operation_kind) {
  return (capability_kind ==
              UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1 &&
          operation_kind ==
              UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1) ||
         (capability_kind ==
              UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1 &&
          operation_kind ==
              UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_PERCENT_V1) ||
         (capability_kind ==
              UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1 &&
          operation_kind ==
              UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_PASCAL_V1);
}

static int add_size(size_t a, size_t b, size_t *out) {
  if (out == NULL || b > SIZE_MAX - a) return 0;
  *out = a + b;
  return 1;
}

static int mul_size(size_t a, size_t b, size_t *out) {
  if (out == NULL || (b != 0U && a > SIZE_MAX / b)) return 0;
  *out = a * b;
  return 1;
}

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

static uim_status_t pool_status(uim_status_t status) {
  if (status == UIM_OK || status == UIM_ERR_BUDGET_EXCEEDED ||
      status == UIM_ERR_OUT_OF_MEMORY || status == UIM_ERR_BUSY)
    return status;
  return UIM_ERR_INTERNAL;
}

static size_t place_array(size_t offset, size_t count, size_t element_size,
                          size_t *array_offset) {
  size_t bytes;
  if (array_offset == NULL || !mul_size(count, element_size, &bytes) ||
      !add_size(offset, bytes, &offset)) return 0U;
  *array_offset = offset - bytes;
  return offset;
}

static int valid_time(const uim_core_runtime_t *runtime,
                      const uim_time_point_v1_t *now) {
  return runtime != NULL && now != NULL &&
      now->struct_size == sizeof(*now) &&
      now->abi_version == UIM_CORE_RUNTIME_ABI_VERSION_1 &&
      now->time_domain_id == runtime->domain && now->epoch_id == runtime->epoch &&
      now->uncertainty_ns == 0U && zeros64(now->reserved, 2U) &&
      (!runtime->has_now || now->nanoseconds >= runtime->last_now);
}

static int runtime_running(const uim_core_runtime_t *runtime) {
  uim_core_state_t state;
  return runtime != NULL && !runtime->quiescing &&
      uim_core_get_state(runtime->core, &state) == UIM_OK &&
      state == UIM_STATE_RUNNING;
}

static int allowed_peer(const uim_remote_capability_manager_t *manager,
                        const uint8_t *id) {
  size_t i;
  for (i = 0U; i < manager->allowed_peer_count; ++i)
    if (memcmp(manager->allowed_peers[i].device_id, id,
               UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0)
      return 1;
  return 0;
}

static int same_request_peer(const uint8_t *a, uint64_t ag,
                             const uint8_t *b, uint64_t bg) {
  return ag == bg && memcmp(a, b, UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0;
}

static int expiry_passed(uint64_t expires_at_ns, uint64_t now_ns);

static client_request_t *find_client_request(
    uim_remote_capability_manager_t *manager, uint64_t request_id) {
  size_t i;
  for (i = 0U; i < manager->in_flight_capacity; ++i)
    if (manager->client_requests[i].active &&
        manager->client_requests[i].request_id == request_id)
      return &manager->client_requests[i];
  return NULL;
}

static server_request_t *find_server_request(
    uim_remote_capability_manager_t *manager, const uint8_t *peer_id,
    uint64_t peer_generation, uint64_t request_id) {
  size_t i;
  for (i = 0U; i < manager->in_flight_capacity; ++i) {
    server_request_t *entry = &manager->server_requests[i];
    if (entry->active && entry->request_id == request_id &&
        same_request_peer(entry->peer_id, entry->peer_generation, peer_id,
                          peer_generation))
      return entry;
  }
  return NULL;
}

static dedupe_entry_t *find_dedupe(
    uim_remote_capability_manager_t *manager, const uint8_t *peer_id,
    uint64_t peer_generation, uint64_t request_id, uint64_t now_ns) {
  size_t i;
  for (i = 0U; i < manager->dedupe_capacity; ++i) {
    dedupe_entry_t *entry = &manager->dedupe[i];
    if (entry->active && entry->completed &&
        expiry_passed(entry->expires_at_ns, now_ns))
      memset(entry, 0, sizeof(*entry));
    if (entry->active && entry->completed && entry->request_id == request_id &&
        same_request_peer(entry->peer_id, entry->peer_generation, peer_id,
                          peer_generation))
      return entry;
  }
  return NULL;
}

static dedupe_entry_t *dedupe_free_slot(
    uim_remote_capability_manager_t *manager, uint64_t now_ns) {
  size_t i;
  for (i = 0U; i < manager->dedupe_capacity; ++i) {
    dedupe_entry_t *entry = &manager->dedupe[i];
    if (entry->active && entry->completed &&
        expiry_passed(entry->expires_at_ns, now_ns))
      memset(entry, 0, sizeof(*entry));
    if (!entry->active) return entry;
  }
  return NULL;
}

static void set_expiry(uint64_t now_ns, uint64_t ttl, uint64_t *out) {
  *out = ttl > UINT64_MAX - now_ns ? UINT64_MAX : now_ns + ttl;
}

static int expiry_passed(uint64_t expires_at_ns, uint64_t now_ns) {
  return expires_at_ns != UINT64_MAX && expires_at_ns <= now_ns;
}

static void make_response(uim_core_remote_capability_response_v1_t *out,
                          uint32_t kind, uint32_t status, uint64_t request_id,
                          const uint8_t *source_id, uint64_t source_generation) {
  memset(out, 0, sizeof(*out));
  out->struct_size = sizeof(*out);
  out->abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
  out->response_kind = kind;
  out->status = status;
  memcpy(out->source_device_id, source_id, UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  out->source_session_generation = source_generation;
  out->request_id = request_id;
}

static uim_status_t queue_response(
    uim_remote_capability_manager_t *manager,
    const uim_core_remote_capability_response_v1_t *response);

static uim_status_t queue_request_terminal(
    uim_remote_capability_manager_t *manager,
    const client_request_t *request) {
  uim_core_remote_capability_response_v1_t response;
  const uint32_t response_kind = request->kind == CLIENT_REQUEST_QUERY
      ? UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1
      : UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1;
  const uint32_t response_status = request->kind == CLIENT_REQUEST_QUERY
      ? UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT
      : UIM_CORE_REMOTE_CAPABILITY_STATUS_UNKNOWN;
  make_response(&response, response_kind, response_status,
      request->request_id, request->peer_id, request->peer_generation);
  if (request->kind == CLIENT_REQUEST_QUERY) {
    response.cursor = request->cursor;
    response.next_cursor = request->cursor;
  } else {
    response.operation_kind = request->operation_kind;
  }
  return queue_response(manager, &response);
}

static uim_status_t queue_response(
    uim_remote_capability_manager_t *manager,
    const uim_core_remote_capability_response_v1_t *response) {
  size_t index;
  /* Task-owned invocation responses are consumed into the owning task's
     bounded result slot. Other responses remain available to the public ring. */
  if (response->response_kind ==
          UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 &&
      manager->owner != NULL && manager->owner->tasks != NULL &&
      uim_task_remote_response_consumed(manager->owner->tasks, response))
    return UIM_OK;
  if (manager->response_count == manager->response_capacity)
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  index = (manager->response_head + manager->response_count) %
          manager->response_capacity;
  manager->responses[index] = *response;
  ++manager->response_count;
  return UIM_OK;
}

static int valid_capability_output(uim_capability_view_v1_t *view) {
  memset(view, 0, sizeof(*view));
  view->struct_size = sizeof(*view);
  view->abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  return 1;
}

static uim_status_t send_peer_message(
    uim_core_runtime_t *runtime,
    const uint8_t destination[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    uint32_t wire_version, uint32_t type, const void *payload,
    uint64_t payload_size,
    uim_core_message_id_v1_t *out_id) {
  uint64_t address = 0U, generation = 0U;
  if (wire_version == REMOTE_PROTOCOL_VERSION_V2) {
    if (uim_identity_resolve_peer(runtime->identity, destination,
          runtime->last_now, &address, &generation))
      return uim_core_runtime_message_send(runtime, address, type,
          payload, payload_size, out_id);
    if (runtime->routing == NULL) return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
    return uim_core_runtime_routed_message_send(runtime, destination, type,
        payload, payload_size, out_id);
  }
  if (uim_identity_resolve_peer(runtime->identity, destination,
        runtime->last_now, &address, &generation))
    return uim_core_runtime_message_send(runtime, address, type, payload,
        payload_size, out_id);
  if (runtime->routing != NULL)
    return uim_core_runtime_routed_message_send(runtime, destination, type,
        payload, payload_size, out_id);
  return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
}

static uim_status_t send_query_response(
    uim_core_runtime_t *runtime,
    const uint8_t destination[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    uint32_t wire_version, uint64_t request_id, uint32_t cursor,
    uint64_t source_generation, uint64_t requester_generation, uint32_t status,
    const uim_remote_capability_descriptor_v1_t *descriptors,
    uint32_t count, uint32_t next_cursor) {
  unsigned char payload[REMOTE_QUERY_RESULT_HEADER_SIZE_V2 +
      UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1 * REMOTE_DESCRIPTOR_WIRE_SIZE];
  uim_core_message_id_v1_t message_id;
  const size_t header_size = wire_version == REMOTE_PROTOCOL_VERSION_V2
      ? REMOTE_QUERY_RESULT_HEADER_SIZE_V2
      : REMOTE_QUERY_RESULT_HEADER_SIZE_V1;
  size_t offset = header_size;
  uint32_t i, j;
  memset(payload, 0, sizeof(payload));
  write_u32(payload, wire_version);
  write_u64(payload + 4U, request_id);
  write_u64(payload + 12U, source_generation);
  write_u32(payload + 20U, status);
  write_u32(payload + 24U, cursor);
  write_u32(payload + 28U, next_cursor);
  write_u32(payload + 32U, count);
  if (wire_version == REMOTE_PROTOCOL_VERSION_V2)
    write_u64(payload + REMOTE_QUERY_RESULT_HEADER_SIZE_V1,
              requester_generation);
  for (i = 0U; i < count; ++i) {
    const uim_remote_capability_descriptor_v1_t *descriptor = &descriptors[i];
    write_u64(payload + offset, descriptor->remote_token);
    write_u32(payload + offset + 8U, descriptor->capability_kind);
    write_u32(payload + offset + 12U, descriptor->operation_kind_count);
    for (j = 0U; j < UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1; ++j)
      write_u32(payload + offset + 16U + j * 4U, descriptor->operation_kinds[j]);
    offset += REMOTE_DESCRIPTOR_WIRE_SIZE;
  }
  memset(&message_id, 0, sizeof(message_id));
  offset = header_size + (size_t)count * REMOTE_DESCRIPTOR_WIRE_SIZE;
  return send_peer_message(runtime, destination, wire_version,
      wire_version == REMOTE_PROTOCOL_VERSION_V2
          ? UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_RESULT_V2
          : UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_RESULT_V1,
      payload, offset, &message_id);
}

static uim_status_t send_invoke_response(
    uim_core_runtime_t *runtime,
    const uint8_t destination[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    uint32_t wire_version, uint64_t request_id, uint64_t source_generation,
    uint64_t requester_generation, uint32_t status, uint32_t operation_kind,
    uint32_t result_code, const uint8_t *result, uint32_t result_size) {
  unsigned char payload[REMOTE_INVOKE_RESULT_SIZE_V2];
  uim_core_message_id_v1_t message_id;
  memset(payload, 0, sizeof(payload));
  write_u32(payload, wire_version);
  write_u64(payload + 4U, request_id);
  write_u64(payload + 12U, source_generation);
  write_u32(payload + 20U, status);
  write_u32(payload + 24U, operation_kind);
  write_u32(payload + 28U, result_code);
  write_u32(payload + 32U, result_size);
  if (result_size > 0U && result != NULL)
    memcpy(payload + 36U, result, result_size);
  if (wire_version == REMOTE_PROTOCOL_VERSION_V2)
    write_u64(payload + REMOTE_INVOKE_RESULT_SIZE_V1,
              requester_generation);
  memset(&message_id, 0, sizeof(message_id));
  return send_peer_message(runtime, destination, wire_version,
      wire_version == REMOTE_PROTOCOL_VERSION_V2
          ? UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V2
          : UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V1,
      payload, wire_version == REMOTE_PROTOCOL_VERSION_V2
          ? REMOTE_INVOKE_RESULT_SIZE_V2 : REMOTE_INVOKE_RESULT_SIZE_V1,
      &message_id);
}

static uim_status_t send_request(uim_core_runtime_t *runtime,
                                 const client_request_t *request) {
  unsigned char payload[REMOTE_INVOKE_REQUEST_SIZE];
  uim_core_message_id_v1_t message_id;
  uint64_t address = 0U, session_generation = 0U;
  uim_status_t status;
  const int is_neighbor = uim_identity_resolve_peer(runtime->identity, request->peer_id,
                                runtime->last_now, &address,
                                &session_generation);
  if (is_neighbor &&
      request->peer_generation != 0U &&
      session_generation != request->peer_generation)
    return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
  if (request->wire_version == REMOTE_PROTOCOL_VERSION_V1 && !is_neighbor)
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  if (request->wire_version == REMOTE_PROTOCOL_VERSION_V2 && !is_neighbor &&
      runtime->routing == NULL)
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  memset(payload, 0, sizeof(payload));
  write_u32(payload, request->wire_version);
  write_u64(payload + 4U, request->request_id);
  write_u64(payload + 12U, request->peer_generation);
  if (request->kind == CLIENT_REQUEST_QUERY) {
    write_u32(payload + 20U, request->cursor);
    memset(&message_id, 0, sizeof(message_id));
    status = request->wire_version == REMOTE_PROTOCOL_VERSION_V2 && !is_neighbor
        ? uim_core_runtime_routed_message_send(runtime, request->peer_id,
            UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V2, payload,
            REMOTE_QUERY_REQUEST_SIZE, &message_id)
        : uim_core_runtime_message_send(runtime, address,
            request->wire_version == REMOTE_PROTOCOL_VERSION_V2
                ? UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V2
                : UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V1, payload,
            REMOTE_QUERY_REQUEST_SIZE, &message_id);
  } else {
    write_u64(payload + 20U, request->remote_token);
    write_u32(payload + 28U, request->operation_kind);
    write_u32(payload + 32U, 0U);
    memset(&message_id, 0, sizeof(message_id));
    status = request->wire_version == REMOTE_PROTOCOL_VERSION_V2 && !is_neighbor
        ? uim_core_runtime_routed_message_send(runtime, request->peer_id,
            UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V2, payload,
            sizeof(payload), &message_id)
        : uim_core_runtime_message_send(runtime, address,
            request->wire_version == REMOTE_PROTOCOL_VERSION_V2
                ? UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V2
                : UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V1, payload,
            sizeof(payload), &message_id);
  }
  return status;
}

static uim_status_t validate_response(const uim_core_remote_capability_response_v1_t *r) {
  size_t i, j;
  if (r == NULL || r->struct_size != sizeof(*r) ||
      r->abi_version != UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(r->reserved, 2U) || r->request_id == 0U ||
      all_zero(r->source_device_id, sizeof(r->source_device_id)) ||
      (r->source_session_generation == 0U &&
       !(r->response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1 &&
         r->status == UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT)) ||
      r->status > UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT ||
      r->capability_count > UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1 ||
      r->result_size > UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1) {
    if (r->operation_kind != 0U || r->result_code != 0U || r->result_size != 0U)
      return UIM_ERR_INVALID_ARGUMENT;
    if (r->status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
        (r->capability_count != 0U || r->next_cursor != r->cursor))
      return UIM_ERR_INVALID_ARGUMENT;
    if (r->status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
        (r->next_cursor < r->cursor ||
         r->next_cursor - r->cursor != r->capability_count))
      return UIM_ERR_INVALID_ARGUMENT;
    for (i = 0U; i < UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1; ++i) {
      const uim_remote_capability_descriptor_v1_t *d = &r->capabilities[i];
      if (i >= r->capability_count) {
        if (d->remote_token != 0U || d->capability_kind != 0U ||
            d->operation_kind_count != 0U) return UIM_ERR_INVALID_ARGUMENT;
        for (j = 0U; j < UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1; ++j)
          if (d->operation_kinds[j] != 0U) return UIM_ERR_INVALID_ARGUMENT;
        continue;
      }
      if (d->remote_token == 0U || d->capability_kind == 0U ||
          d->operation_kind_count == 0U ||
          d->operation_kind_count > UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1)
        return UIM_ERR_INVALID_ARGUMENT;
      for (j = 0U; j < i; ++j)
        if (r->capabilities[j].remote_token == d->remote_token)
          return UIM_ERR_INVALID_ARGUMENT;
      for (j = 0U; j < d->operation_kind_count; ++j) {
        size_t k;
        if (d->operation_kinds[j] == 0U)
          return UIM_ERR_INVALID_ARGUMENT;
        for (k = 0U; k < j; ++k)
          if (d->operation_kinds[k] == d->operation_kinds[j])
            return UIM_ERR_INVALID_ARGUMENT;
      }
      for (j = d->operation_kind_count;
           j < UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1; ++j)
        if (d->operation_kinds[j] != 0U) return UIM_ERR_INVALID_ARGUMENT;
    }
  } else if (r->response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1) {
    if (r->capability_count != 0U || r->cursor != 0U || r->next_cursor != 0U)
      return UIM_ERR_INVALID_ARGUMENT;
    if ((r->status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
         r->result_size != UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1) ||
        (r->status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
         r->result_size != 0U) ||
        (r->status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
         r->status != UIM_CORE_REMOTE_CAPABILITY_STATUS_FAILED &&
         r->result_code != 0U) ||
        !all_zero(r->result + r->result_size,
                  sizeof(r->result) - r->result_size))
      return UIM_ERR_INVALID_ARGUMENT;
    for (i = 0U; i < UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1; ++i) {
      const uim_remote_capability_descriptor_v1_t *d = &r->capabilities[i];
      if (d->remote_token != 0U || d->capability_kind != 0U ||
          d->operation_kind_count != 0U) return UIM_ERR_INVALID_ARGUMENT;
      for (j = 0U; j < UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1; ++j)
        if (d->operation_kinds[j] != 0U) return UIM_ERR_INVALID_ARGUMENT;
    }
  } else {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  return UIM_OK;
}

uint32_t uim_core_remote_capability_abi_version(void) {
  return UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
}

uim_status_t uim_remote_capability_open(
    uim_core_runtime_t *runtime, const uim_core_remote_capability_config_v1_t *config,
    const uim_core_remote_capability_peer_v1_t *allowed, size_t allowed_count,
    uim_remote_capability_manager_t **out) {
  size_t total, client_offset, server_offset, response_offset, dedupe_offset,
      reference_offset, peer_offset, bytes;
  uim_pool_config_t pool_config;
  uim_pool_t *pool = NULL;
  void *storage = NULL;
  uim_remote_capability_manager_t *manager;
  size_t i, j;
  uim_status_t status;
  if (runtime == NULL || config == NULL || out == NULL || *out != NULL ||
      config->struct_size != sizeof(*config) ||
      config->abi_version != UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (config->max_in_flight == 0U || config->max_in_flight > SIZE_MAX ||
      config->response_capacity == 0U || config->response_capacity > SIZE_MAX ||
      config->response_capacity < config->max_in_flight ||
      config->dedupe_capacity == 0U || config->dedupe_capacity > SIZE_MAX ||
      config->reference_capacity <
          UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1 ||
      config->reference_capacity > SIZE_MAX ||
      config->dedupe_ttl_ns == 0U || allowed_count > UIM_CORE_REMOTE_CAPABILITY_MAX_ALLOWED_PEERS_V1 ||
      (allowed_count != 0U && allowed == NULL) || !zeros64(config->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < allowed_count; ++i) {
    if (all_zero(allowed[i].device_id, sizeof(allowed[i].device_id)) ||
        !zeros64(allowed[i].reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
    for (j = 0U; j < i; ++j)
      if (memcmp(allowed[i].device_id, allowed[j].device_id,
                 UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0)
        return UIM_ERR_INVALID_ARGUMENT;
  }
  total = sizeof(*manager);
  total = place_array(total, (size_t)config->max_in_flight,
                      sizeof(client_request_t), &client_offset);
  total = total == 0U ? 0U : place_array(total, (size_t)config->max_in_flight,
                      sizeof(server_request_t), &server_offset);
  total = total == 0U ? 0U : place_array(total, (size_t)config->response_capacity,
                      sizeof(uim_core_remote_capability_response_v1_t), &response_offset);
  total = total == 0U ? 0U : place_array(total, (size_t)config->dedupe_capacity,
                      sizeof(dedupe_entry_t), &dedupe_offset);
  total = total == 0U ? 0U : place_array(total, (size_t)config->reference_capacity,
                      sizeof(reference_entry_t), &reference_offset);
  total = total == 0U ? 0U : place_array(total, allowed_count,
                      sizeof(uim_core_remote_capability_peer_v1_t), &peer_offset);
  if (total == 0U || !add_size(total, 0U, &bytes)) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  pool_config.capacity = 1U;
  pool_config.object_size = bytes;
  pool_config.alignment = _Alignof(max_align_t);
  status = uim_pool_open(runtime->core, &pool_config, &pool);
  if (status != UIM_OK) return status;
  status = uim_pool_take(pool, &storage);
  if (status != UIM_OK) {
    (void)uim_pool_close(&pool);
    return pool_status(status);
  }
  memset(storage, 0, bytes);
  manager = (uim_remote_capability_manager_t *)storage;
  manager->pool = pool;
  manager->owner = runtime;
  manager->in_flight_capacity = (size_t)config->max_in_flight;
  manager->response_capacity = (size_t)config->response_capacity;
  manager->dedupe_capacity = (size_t)config->dedupe_capacity;
  manager->reference_capacity = (size_t)config->reference_capacity;
  manager->allowed_peer_count = allowed_count;
  manager->dedupe_ttl_ns = config->dedupe_ttl_ns;
  manager->next_request_id = 1U;
  manager->client_requests = (client_request_t *)((unsigned char *)storage + client_offset);
  manager->server_requests = (server_request_t *)((unsigned char *)storage + server_offset);
  manager->responses = (uim_core_remote_capability_response_v1_t *)((unsigned char *)storage + response_offset);
  manager->dedupe = (dedupe_entry_t *)((unsigned char *)storage + dedupe_offset);
  manager->references = (reference_entry_t *)((unsigned char *)storage + reference_offset);
  manager->allowed_peers = (uim_core_remote_capability_peer_v1_t *)((unsigned char *)storage + peer_offset);
  if (allowed_count != 0U)
    memcpy(manager->allowed_peers, allowed,
           allowed_count * sizeof(*manager->allowed_peers));
  *out = manager;
  return UIM_OK;
}

uim_status_t uim_remote_capability_close(uim_remote_capability_manager_t **inout) {
  uim_remote_capability_manager_t *manager;
  size_t i;
  uim_pool_t *pool;
  void *storage;
  uim_status_t status;
  if (inout == NULL || *inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  manager = *inout;
  if (uim_remote_capability_preflight_close(manager) != UIM_OK)
    return UIM_ERR_BUSY;
  for (i = 0U; i < manager->in_flight_capacity; ++i)
    if (manager->client_requests[i].active || manager->server_requests[i].active)
      return UIM_ERR_BUSY;
  for (i = 0U; i < manager->dedupe_capacity; ++i)
    memset(&manager->dedupe[i], 0, sizeof(manager->dedupe[i]));
  for (i = 0U; i < manager->reference_capacity; ++i)
    memset(&manager->references[i], 0, sizeof(manager->references[i]));
  pool = manager->pool;
  storage = manager;
  status = uim_pool_release(pool, &storage);
  if (status != UIM_OK) return status;
  *inout = NULL;
  return pool_status(uim_pool_close(&pool));
}

uim_status_t uim_remote_capability_preflight_close(
    const uim_remote_capability_manager_t *manager) {
  size_t i;
  if (manager == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (manager->faulted) return UIM_ERR_BUSY;
  if (manager->response_count != 0U) return UIM_ERR_BUSY;
  for (i = 0U; i < manager->in_flight_capacity; ++i)
    if (manager->client_requests[i].active || manager->server_requests[i].active)
      return UIM_ERR_BUSY;
  return UIM_OK;
}

uim_status_t uim_remote_capability_quiesce(
    uim_remote_capability_manager_t *manager) {
  size_t i;
  if (manager == NULL || manager->faulted) return UIM_ERR_INVALID_STATE;
  for (i = 0U; i < manager->in_flight_capacity; ++i) {
    client_request_t *request = &manager->client_requests[i];
    uim_status_t status;
    if (!request->active) continue;
    status = queue_request_terminal(manager, request);
    if (status != UIM_OK) return UIM_ERR_BUSY;
    memset(request, 0, sizeof(*request));
  }
  return UIM_OK;
}

int uim_remote_capability_next_deadline(
    const uim_remote_capability_manager_t *manager,
    uint64_t *out_deadline_ns) {
  size_t i;
  int found = 0;
  uint64_t deadline = UINT64_MAX;
  if (manager == NULL || out_deadline_ns == NULL) return 0;
  for (i = 0U; i < manager->in_flight_capacity; ++i) {
    const client_request_t *request = &manager->client_requests[i];
    if (!request->active || request->expires_at_ns == UINT64_MAX) continue;
    if (!found || request->expires_at_ns < deadline) {
      deadline = request->expires_at_ns;
      found = 1;
    }
  }
  if (found) *out_deadline_ns = deadline;
  return found;
}

static uim_status_t receive_query(uim_core_runtime_t *runtime,
    uim_remote_capability_manager_t *manager,
    const uim_identity_message_info_t *message,
    uint64_t source_generation, uint64_t now_ns, uint32_t wire_version) {
  const unsigned char *payload = message->payload;
  const uint64_t request_id = read_u64(payload + 4U);
  const uint64_t target_generation = read_u64(payload + 12U);
  const uint32_t cursor = read_u32(payload + 20U);
  uim_remote_capability_descriptor_v1_t descriptors[
      UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1];
  uint32_t count = 0U, next_cursor = cursor, response_status;
  size_t total, i;
  uim_status_t status;
  memset(descriptors, 0, sizeof(descriptors));
  if (message->payload_size != REMOTE_QUERY_REQUEST_SIZE ||
      read_u32(payload) != wire_version || request_id == 0U ||
      (wire_version == REMOTE_PROTOCOL_VERSION_V1 && target_generation == 0U) ||
      cursor > UINT32_MAX - UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  response_status = target_generation == 0U ||
      target_generation == runtime->message_session_generation
      ? UIM_CORE_REMOTE_CAPABILITY_STATUS_OK
      : UIM_CORE_REMOTE_CAPABILITY_STATUS_STALE_REFERENCE;
  if (!allowed_peer(manager, message->source_device_id))
    response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_ACCESS_DENIED;
  total = uim_capability_registry_count(runtime->capabilities);
  if (total > UINT32_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (response_status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
      cursor < total) {
    const size_t page_size = wire_version == REMOTE_PROTOCOL_VERSION_V2
        ? UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V2
        : UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1;
    const size_t limit = cursor + page_size;
    for (i = cursor; i < total && i < limit; ++i) {
      uim_capability_id_v1_t local_id;
      uim_capability_view_v1_t view;
      valid_capability_output(&view);
      status = uim_capability_registry_at(runtime->capabilities, i,
                                           &local_id, &view);
      if (status != UIM_OK) return status;
      descriptors[count].remote_token = (uint64_t)i + 1U;
      descriptors[count].capability_kind = view.capability_kind;
      descriptors[count].operation_kind_count = view.operation_kind_count;
      memcpy(descriptors[count].operation_kinds, view.operation_kinds,
             sizeof(descriptors[count].operation_kinds));
      ++count;
    }
    next_cursor = (uint32_t)(cursor + count);
  }
  if (cursor > total) response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_STALE_REFERENCE;
  if (response_status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK) count = 0U;
  status = send_query_response(runtime, message->source_device_id, wire_version,
      request_id, cursor, runtime->message_session_generation, source_generation,
      response_status, descriptors, count, next_cursor);
  (void)now_ns;
  return status;
}

static uim_status_t receive_invoke(uim_core_runtime_t *runtime,
    uim_remote_capability_manager_t *manager,
    const uim_identity_message_info_t *message,
    uint64_t source_generation, uint64_t now_ns, uint32_t wire_version) {
  const unsigned char *payload = message->payload;
  const uint64_t request_id = read_u64(payload + 4U);
  const uint64_t target_generation = read_u64(payload + 12U);
  const uint64_t token = read_u64(payload + 20U);
  const uint32_t operation_kind = read_u32(payload + 28U);
  const uint32_t request_size = read_u32(payload + 32U);
  uint32_t response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_OK;
  uim_capability_id_v1_t local_id;
  uim_capability_view_v1_t capability;
  uim_operation_handle_t operation;
  server_request_t *pending = NULL;
  dedupe_entry_t *cached;
  dedupe_entry_t *reservation;
  size_t i;
  uint64_t submit_sequence;
  unsigned char provider_request = REMOTE_PROVIDER_REQUEST;
  uim_status_t status;
  if (message->payload_size != REMOTE_INVOKE_REQUEST_SIZE ||
      read_u32(payload) != wire_version || request_id == 0U ||
      target_generation == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  memset(&capability, 0, sizeof(capability));
  if (!allowed_peer(manager, message->source_device_id))
    response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_ACCESS_DENIED;
  else if (target_generation != runtime->message_session_generation)
    response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_STALE_REFERENCE;
  else if (token == 0U || token > uim_capability_registry_count(runtime->capabilities))
    response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_STALE_REFERENCE;
  else if (request_size != 0U)
    response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_UNSUPPORTED;
  if (operation_kind ==
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_PERCENT_V1)
    provider_request = (unsigned char)'H';
  else if (operation_kind ==
      UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_PASCAL_V1)
    provider_request = (unsigned char)'P';

  pending = find_server_request(manager, message->source_device_id,
                                 source_generation, request_id);
  if (pending != NULL) {
    if (pending->wire_version != wire_version ||
        pending->operation_kind != operation_kind ||
        pending->remote_token != token)
      return UIM_CORE_REMOTE_CAPABILITY_ERR_REPLAY;
    if (pending->response_sent) {
      cached = find_dedupe(manager, message->source_device_id,
                           source_generation, request_id, now_ns);
      if (cached != NULL)
        return send_invoke_response(runtime, message->source_device_id,
            wire_version, request_id, runtime->message_session_generation,
            source_generation, cached->response_status,
            cached->operation_kind, cached->result_code, cached->result,
            cached->result_size);
    }
    if (pending->unknown_sent)
      return send_invoke_response(runtime, message->source_device_id, wire_version,
          request_id, runtime->message_session_generation, source_generation,
          UIM_CORE_REMOTE_CAPABILITY_STATUS_UNKNOWN, operation_kind, 0U,
          NULL, 0U);
    return UIM_OK;
  }
  cached = find_dedupe(manager, message->source_device_id,
                        source_generation, request_id, now_ns);
  if (cached != NULL) {
    if (cached->wire_version != wire_version || cached->remote_token != token ||
        cached->operation_kind != operation_kind)
      return UIM_CORE_REMOTE_CAPABILITY_ERR_REPLAY;
    return send_invoke_response(runtime, message->source_device_id, wire_version,
        request_id, runtime->message_session_generation, source_generation,
        cached->response_status,
        cached->operation_kind, cached->result_code, cached->result,
        cached->result_size);
  }
  if (response_status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK) {
    valid_capability_output(&capability);
    if (uim_capability_registry_at(runtime->capabilities,
          (size_t)(token - 1U), &local_id, &capability) != UIM_OK)
      response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_STALE_REFERENCE;
    else if (!supported_observation(capability.capability_kind,
                                    operation_kind) ||
             !uim_provider_registry_supports(runtime->providers,
                 capability.logical_provider_id, operation_kind) ||
             capability.operation_kind_count == 0U ||
             capability.operation_kinds[0] != operation_kind)
      response_status = UIM_CORE_REMOTE_CAPABILITY_STATUS_UNSUPPORTED;
  }
  if (response_status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK)
    return send_invoke_response(runtime, message->source_device_id, wire_version,
        request_id, runtime->message_session_generation, source_generation,
        response_status, operation_kind,
        0U, NULL, 0U);
  for (i = 0U; i < manager->in_flight_capacity; ++i)
    if (!manager->server_requests[i].active) { pending = &manager->server_requests[i]; break; }
  reservation = dedupe_free_slot(manager, now_ns);
  if (pending == NULL || reservation == NULL || runtime->submit_sequence == UINT64_MAX)
    return send_invoke_response(runtime, message->source_device_id, wire_version,
        request_id, runtime->message_session_generation, source_generation,
        UIM_CORE_REMOTE_CAPABILITY_STATUS_BUSY,
        operation_kind, 0U, NULL, 0U);
  submit_sequence = runtime->submit_sequence + 1U;
  status = uim_operation_submit_provider(runtime->operations,
      capability.logical_provider_id, operation_kind, submit_sequence,
      &provider_request, sizeof(provider_request), &operation) ==
      UIM_OPERATION_OK ? UIM_OK : UIM_ERR_BUSY;
  if (status != UIM_OK)
    return send_invoke_response(runtime, message->source_device_id, wire_version,
        request_id, runtime->message_session_generation, source_generation,
        UIM_CORE_REMOTE_CAPABILITY_STATUS_BUSY,
        operation_kind, 0U, NULL, 0U);
  memset(reservation, 0, sizeof(*reservation));
  reservation->active = 1U;
  reservation->request_id = request_id;
  reservation->peer_generation = source_generation;
  reservation->remote_token = token;
  reservation->operation_kind = operation_kind;
  reservation->wire_version = wire_version;
  memcpy(reservation->peer_id, message->source_device_id,
         UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  runtime->submit_sequence = submit_sequence;
  memset(pending, 0, sizeof(*pending));
  pending->active = 1U;
  pending->request_id = request_id;
  pending->peer_generation = source_generation;
  pending->remote_token = token;
  pending->dedupe_index = (size_t)(reservation - manager->dedupe);
  pending->operation = operation;
  pending->operation_kind = operation_kind;
  pending->wire_version = wire_version;
  memcpy(pending->peer_id, message->source_device_id,
         UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  return UIM_OK;
}

static int request_matches(const client_request_t *pending,
    const uint8_t *device_id, uint64_t session, uint64_t request_id,
    uint32_t kind, uint32_t wire_version) {
  return pending->active && pending->request_id == request_id &&
      pending->wire_version == wire_version &&
      (pending->peer_generation == session ||
       (kind == CLIENT_REQUEST_QUERY && wire_version == REMOTE_PROTOCOL_VERSION_V2 &&
        pending->peer_generation == 0U)) &&
      pending->kind == kind &&
      memcmp(pending->peer_id, device_id, UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0;
}

static uim_status_t receive_response(
    uim_remote_capability_manager_t *manager,
    const uim_identity_message_info_t *message, uint64_t source_generation,
    uint64_t now_ns, uint32_t response_kind, uint32_t wire_version,
    uint64_t requester_generation) {
  const unsigned char *p = message->payload;
  uim_core_remote_capability_response_v1_t response;
  uint64_t request_id;
  uint32_t status, cursor, next_cursor, count, i, j;
  size_t expected;
  client_request_t *pending = NULL;
  uim_status_t result;
  if (message->payload_size < 24U || read_u32(p) != wire_version)
    return UIM_ERR_ABI_MISMATCH;
  request_id = read_u64(p + 4U);
  if (read_u64(p + 12U) != source_generation)
    return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
  status = read_u32(p + 20U);
  if (response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1) {
    const size_t header_size = wire_version == REMOTE_PROTOCOL_VERSION_V2
        ? REMOTE_QUERY_RESULT_HEADER_SIZE_V2
        : REMOTE_QUERY_RESULT_HEADER_SIZE_V1;
    if (wire_version == REMOTE_PROTOCOL_VERSION_V2 &&
        requester_generation != manager->owner->message_session_generation)
      return UIM_OK;
    if (message->payload_size < header_size)
      return UIM_ERR_INVALID_ARGUMENT;
    cursor = read_u32(p + 24U);
    next_cursor = read_u32(p + 28U);
    count = read_u32(p + 32U);
    if (count > (wire_version == REMOTE_PROTOCOL_VERSION_V2
          ? UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V2
          : UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1))
      return UIM_ERR_INVALID_ARGUMENT;
    expected = header_size + count * REMOTE_DESCRIPTOR_WIRE_SIZE;
    if (message->payload_size != expected)
      return UIM_ERR_INVALID_ARGUMENT;
    for (i = 0U; i < manager->in_flight_capacity; ++i)
      if (request_matches(&manager->client_requests[i], message->source_device_id,
          source_generation, request_id, CLIENT_REQUEST_QUERY, wire_version)) {
        pending = &manager->client_requests[i]; break;
      }
    if (pending == NULL) return UIM_OK;
    if (pending->peer_generation == 0U)
      pending->peer_generation = source_generation;
    if (pending->cursor != cursor) return UIM_CORE_REMOTE_CAPABILITY_ERR_REPLAY;
    if (status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK && count == 0U) {
      make_response(&response, response_kind, status, request_id,
                    message->source_device_id, source_generation);
      response.cursor = cursor;
      response.next_cursor = next_cursor;
      result = validate_response(&response);
      if (result != UIM_OK) return result;
      result = queue_response(manager, &response);
      if (result != UIM_OK) return result;
      memset(pending, 0, sizeof(*pending));
      return UIM_OK;
    }
    make_response(&response, response_kind, status, request_id,
                  message->source_device_id, source_generation);
    response.cursor = cursor;
    response.next_cursor = next_cursor;
    response.capability_count = count;
    for (i = 0U; i < count; ++i) {
      const size_t offset = header_size + i * REMOTE_DESCRIPTOR_WIRE_SIZE;
      uim_remote_capability_descriptor_v1_t *d = &response.capabilities[i];
      d->remote_token = read_u64(p + offset);
      d->capability_kind = read_u32(p + offset + 8U);
      d->operation_kind_count = read_u32(p + offset + 12U);
      if (d->remote_token == 0U || d->capability_kind == 0U ||
          d->operation_kind_count == 0U ||
          d->operation_kind_count > UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1)
        return UIM_ERR_INVALID_ARGUMENT;
      for (j = 0U; j < UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1; ++j)
        d->operation_kinds[j] = read_u32(p + offset + 16U + j * 4U);
    }
  } else {
    const size_t expected_size = wire_version == REMOTE_PROTOCOL_VERSION_V2
        ? REMOTE_INVOKE_RESULT_SIZE_V2
        : REMOTE_INVOKE_RESULT_SIZE_V1;
    if (wire_version == REMOTE_PROTOCOL_VERSION_V2 &&
        requester_generation != manager->owner->message_session_generation)
      return UIM_OK;
    if (message->payload_size != expected_size)
      return UIM_ERR_INVALID_ARGUMENT;
    const uint32_t operation_kind = read_u32(p + 24U);
    const uint32_t result_code = read_u32(p + 28U);
    const uint32_t result_size = read_u32(p + 32U);
    if (result_size > UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1)
      return UIM_ERR_INVALID_ARGUMENT;
    for (i = 0U; i < manager->in_flight_capacity; ++i)
      if (request_matches(&manager->client_requests[i], message->source_device_id,
          source_generation, request_id, CLIENT_REQUEST_INVOKE, wire_version)) {
        pending = &manager->client_requests[i]; break;
      }
    if (pending == NULL) return UIM_OK;
    if (pending->operation_kind != operation_kind)
      return UIM_CORE_REMOTE_CAPABILITY_ERR_REPLAY;
    make_response(&response, response_kind, status, request_id,
                  message->source_device_id, source_generation);
    response.operation_kind = operation_kind;
    response.result_code = result_code;
    response.result_size = result_size;
    if (result_size != 0U)
      memcpy(response.result, p + 36U, result_size);
  }
  result = validate_response(&response);
  if (result != UIM_OK) return result;
  /* A task-owned invocation completion has its own reserved bounded slot;
     unrelated public responses must not consume that reservation. */
  if (response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 &&
      manager->owner != NULL && manager->owner->tasks != NULL &&
      uim_task_remote_response_consumed(manager->owner->tasks, &response)) {
    memset(pending, 0, sizeof(*pending));
    return UIM_OK;
  }
  if (manager->response_count == manager->response_capacity)
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  if (response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1 &&
      response.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK) {
    size_t slots[UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1];
    for (i = 0U; i < manager->reference_capacity; ++i) {
      reference_entry_t *entry = &manager->references[i];
      if (entry->active &&
          memcmp(entry->device_id, message->source_device_id,
                 UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0 &&
          entry->session_generation != source_generation)
        memset(entry, 0, sizeof(*entry));
    }
    for (i = 0U; i < response.capability_count; ++i) {
      const uim_remote_capability_descriptor_v1_t *descriptor =
          &response.capabilities[i];
      size_t k;
      slots[i] = SIZE_MAX;
      for (k = 0U; k < manager->reference_capacity; ++k) {
        reference_entry_t *entry = &manager->references[k];
        size_t previous;
        int already_selected = 0;
        if (entry->active && expiry_passed(entry->expires_at_ns, now_ns))
          memset(entry, 0, sizeof(*entry));
        if (entry->active && entry->remote_token == descriptor->remote_token &&
            entry->session_generation == source_generation &&
            memcmp(entry->device_id, message->source_device_id,
                   UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) {
          slots[i] = k;
          break;
        }
        if (entry->active) continue;
        for (previous = 0U; previous < i; ++previous)
          if (slots[previous] == k) already_selected = 1;
        if (!already_selected && slots[i] == SIZE_MAX)
          slots[i] = k;
      }
      if (slots[i] == SIZE_MAX) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
    }
    for (i = 0U; i < response.capability_count; ++i) {
      reference_entry_t *entry = &manager->references[slots[i]];
      const uim_remote_capability_descriptor_v1_t *descriptor =
          &response.capabilities[i];
      memset(entry, 0, sizeof(*entry));
      entry->active = 1U;
      entry->remote_token = descriptor->remote_token;
      entry->session_generation = source_generation;
      entry->observed_at_ns = now_ns;
      entry->capability_kind = descriptor->capability_kind;
      entry->operation_kind_count = descriptor->operation_kind_count;
      memcpy(entry->operation_kinds, descriptor->operation_kinds,
             sizeof(entry->operation_kinds));
      memcpy(entry->device_id, message->source_device_id,
             UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
      set_expiry(now_ns, manager->dedupe_ttl_ns, &entry->expires_at_ns);
    }
  }
  result = queue_response(manager, &response);
  if (result != UIM_OK) return result;
  memset(pending, 0, sizeof(*pending));
  return UIM_OK;
}

uim_status_t uim_remote_capability_handle(
    uim_core_runtime_t *runtime, uim_remote_capability_manager_t *manager,
    const uim_identity_message_info_t *message, uint64_t source_address,
    uint64_t source_session, uint64_t now_ns, int *out_handled) {
  if (runtime == NULL || manager == NULL || message == NULL || out_handled == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  (void)source_address;
  *out_handled = 1;
  switch (message->message_type) {
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V1:
    return receive_query(runtime, manager, message, source_session, now_ns,
                         REMOTE_PROTOCOL_VERSION_V1);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V2:
    return receive_query(runtime, manager, message, source_session, now_ns,
                         REMOTE_PROTOCOL_VERSION_V2);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V1:
    return receive_invoke(runtime, manager, message, source_session, now_ns,
                          REMOTE_PROTOCOL_VERSION_V1);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V2:
    return receive_invoke(runtime, manager, message, source_session, now_ns,
                          REMOTE_PROTOCOL_VERSION_V2);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_RESULT_V1:
    return receive_response(manager, message, source_session, now_ns,
        UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1,
        REMOTE_PROTOCOL_VERSION_V1, 0U);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_RESULT_V2:
    return receive_response(manager, message, source_session, now_ns,
        UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1,
        REMOTE_PROTOCOL_VERSION_V2,
        message->payload_size >= REMOTE_QUERY_RESULT_HEADER_SIZE_V2
            ? read_u64(message->payload + REMOTE_QUERY_RESULT_HEADER_SIZE_V1) : 0U);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V1:
    return receive_response(manager, message, source_session, now_ns,
        UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1,
        REMOTE_PROTOCOL_VERSION_V1, 0U);
  case UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V2:
    return receive_response(manager, message, source_session, now_ns,
        UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1,
        REMOTE_PROTOCOL_VERSION_V2,
        message->payload_size >= REMOTE_INVOKE_RESULT_SIZE_V2
            ? read_u64(message->payload + REMOTE_INVOKE_RESULT_SIZE_V1) : 0U);
  default:
    *out_handled = 0;
    return UIM_OK;
  }
}

static int cache_response(uim_remote_capability_manager_t *manager,
    const server_request_t *pending, uint64_t now_ns) {
  dedupe_entry_t *entry = &manager->dedupe[pending->dedupe_index];
  if (!entry->active || entry->request_id != pending->request_id ||
      entry->peer_generation != pending->peer_generation ||
      entry->wire_version != pending->wire_version ||
      entry->remote_token != pending->remote_token ||
      entry->operation_kind != pending->operation_kind ||
      memcmp(entry->peer_id, pending->peer_id, sizeof(entry->peer_id)) != 0)
    return 0;
  entry->response_status = pending->response_status;
  entry->result_code = pending->result_code;
  entry->result_size = pending->result_size;
  memcpy(entry->peer_id, pending->peer_id, sizeof(entry->peer_id));
  memcpy(entry->result, pending->result, sizeof(entry->result));
  entry->completed = 1U;
  set_expiry(now_ns, manager->dedupe_ttl_ns, &entry->expires_at_ns);
  return 1;
}

uim_status_t uim_remote_capability_poll(
    uim_core_runtime_t *runtime, uim_remote_capability_manager_t *manager,
    uint64_t now_ns) {
  size_t i;
  if (runtime == NULL || manager == NULL || manager->faulted)
    return UIM_ERR_INVALID_STATE;
  for (i = 0U; i < manager->in_flight_capacity; ++i) {
    server_request_t *pending = &manager->server_requests[i];
    uim_operation_handle_t handle;
    uim_operation_state_t state;
    uint64_t provider, sequence;
    uint32_t kind;
    size_t request_size, result_capacity;
    if (!pending->active) continue;
    handle = pending->operation;
    if (!uim_operation_lookup_id(runtime->operations, handle, &provider,
          &sequence, &kind, &request_size, &result_capacity, &state)) {
      if (!pending->response_sent && !pending->unknown_sent)
        return UIM_ERR_INTERNAL;
      memset(pending, 0, sizeof(*pending));
      continue;
    }
    if (state == UIM_OPERATION_OUTCOME_UNKNOWN) {
      if (!pending->unknown_sent) {
        if (send_invoke_response(runtime, pending->peer_id, pending->wire_version,
              pending->request_id, runtime->message_session_generation,
              pending->peer_generation,
              UIM_CORE_REMOTE_CAPABILITY_STATUS_UNKNOWN,
              pending->operation_kind, 0U, NULL, 0U) == UIM_OK)
          pending->unknown_sent = 1U;
      }
      continue;
    }
    if (pending->response_sent) {
      uim_operation_handle_t head;
      uim_operation_state_t completion_state;
      uint64_t completion_sequence;
      size_t required = 0U;
      const uim_operation_status_t peek = uim_operation_next_completion(
          runtime->operations, &head, &completion_state, &completion_sequence);
      if (peek != UIM_OPERATION_OK ||
          head.instance_domain != handle.instance_domain ||
          head.slot != handle.slot || head.generation != handle.generation)
        continue;
      if (uim_operation_consume_completion(runtime->operations, handle,
            pending->result, sizeof(pending->result), &required) == UIM_OPERATION_OK) {
        memset(pending, 0, sizeof(*pending));
        continue;
      }
      manager->faulted = 1U;
      return UIM_ERR_INTERNAL;
    }
    {
      uim_operation_handle_t head;
      uim_operation_state_t completion_state;
      uint64_t completion_sequence;
      if (uim_operation_next_completion(runtime->operations, &head,
             &completion_state, &completion_sequence) != UIM_OPERATION_OK ||
          head.instance_domain != handle.instance_domain ||
          head.slot != handle.slot || head.generation != handle.generation)
        continue;
      size_t required = 0U;
      uint32_t result_code = 0U;
      uim_status_t read_status = uim_operation_read_result(runtime->operations,
          handle, pending->result, sizeof(pending->result), &required,
          &result_code) == UIM_OPERATION_OK ? UIM_OK : UIM_ERR_INTERNAL;
      if (read_status != UIM_OK || required > sizeof(pending->result))
        return UIM_ERR_INTERNAL;
      pending->result_size = (uint32_t)required;
      pending->result_code = result_code;
      pending->response_status = completion_state == UIM_OPERATION_COMPLETED
          ? UIM_CORE_REMOTE_CAPABILITY_STATUS_OK
          : UIM_CORE_REMOTE_CAPABILITY_STATUS_FAILED;
      if (send_invoke_response(runtime, pending->peer_id, pending->wire_version,
            pending->request_id, runtime->message_session_generation,
            pending->peer_generation, pending->response_status,
            pending->operation_kind, result_code, pending->result,
            pending->result_size) != UIM_OK)
        continue;
      pending->response_sent = 1U;
      if (!cache_response(manager, pending, now_ns)) {
        manager->faulted = 1U;
        return UIM_ERR_INTERNAL;
      }
      {
        size_t consumed_required = 0U;
        const uim_operation_status_t consumed = uim_operation_consume_completion(
            runtime->operations, handle, pending->result, sizeof(pending->result),
            &consumed_required);
        if (consumed == UIM_OPERATION_OK) {
          memset(pending, 0, sizeof(*pending));
        } else if (consumed != UIM_OPERATION_BUSY) {
          manager->faulted = 1U;
          return UIM_ERR_INTERNAL;
        }
      }
    }
  }
  for (i = 0U; i < manager->in_flight_capacity; ++i) {
    client_request_t *request = &manager->client_requests[i];
    if (request->active && expiry_passed(request->expires_at_ns, now_ns)) {
      const uim_status_t terminal = queue_request_terminal(manager, request);
      if (terminal != UIM_OK) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
      memset(request, 0, sizeof(*request));
    }
  }
  for (i = 0U; i < manager->dedupe_capacity; ++i)
    if (manager->dedupe[i].active && manager->dedupe[i].completed &&
        expiry_passed(manager->dedupe[i].expires_at_ns, now_ns))
      memset(&manager->dedupe[i], 0, sizeof(manager->dedupe[i]));
  for (i = 0U; i < manager->reference_capacity; ++i)
    if (manager->references[i].active &&
        expiry_passed(manager->references[i].expires_at_ns, now_ns))
      memset(&manager->references[i], 0, sizeof(manager->references[i]));
  return UIM_OK;
}

static uim_status_t client_request_submit(
    uim_core_runtime_t *runtime, uim_remote_capability_manager_t *manager,
    const uint8_t *peer_id, uint64_t peer_generation, uint32_t kind,
    uint32_t cursor, uint64_t token, uint32_t operation_kind,
    const uim_time_point_v1_t *now, uint64_t *out_request_id) {
  size_t i;
  client_request_t *slot = NULL;
  size_t active_requests = 0U;
  uint64_t peer_address = 0U, current_generation = 0U;
  uint32_t wire_version;
  uim_status_t status;
  if (!valid_time(runtime, now) || peer_id == NULL || out_request_id == NULL ||
      all_zero(peer_id, UIM_CORE_IDENTITY_DEVICE_ID_BYTES) ||
      (peer_generation == 0U && kind != CLIENT_REQUEST_QUERY))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime_running(runtime)) return UIM_ERR_INVALID_STATE;
  (void)uim_identity_resolve_peer(runtime->identity, peer_id,
      now->nanoseconds, &peer_address, &current_generation);
  wire_version = REMOTE_PROTOCOL_VERSION_V2;
  if (runtime->routing == NULL && current_generation == 0U)
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  for (i = 0U; i < manager->in_flight_capacity; ++i) {
    if (manager->client_requests[i].active) ++active_requests;
    else if (slot == NULL) slot = &manager->client_requests[i];
  }
  if (slot == NULL || manager->request_exhausted ||
      active_requests + manager->response_count >= manager->response_capacity)
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  memset(slot, 0, sizeof(*slot));
  slot->active = 1U;
  slot->request_id = manager->next_request_id;
  slot->peer_generation = peer_generation;
  slot->kind = kind;
  slot->cursor = cursor;
  slot->remote_token = token;
  slot->operation_kind = operation_kind;
  slot->wire_version = wire_version;
  memcpy(slot->peer_id, peer_id, UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  set_expiry(now->nanoseconds, manager->dedupe_ttl_ns, &slot->expires_at_ns);
  runtime->last_now = now->nanoseconds;
  runtime->has_now = 1U;
  status = send_request(runtime, slot);
  if (status != UIM_OK) {
    memset(slot, 0, sizeof(*slot));
    return status;
  }
  *out_request_id = manager->next_request_id;
  if (manager->next_request_id == UINT64_MAX)
    manager->request_exhausted = 1U;
  else
    ++manager->next_request_id;
  return UIM_OK;
}

uim_status_t uim_remote_capability_query(
    uim_core_runtime_t *runtime, uim_remote_capability_manager_t *manager,
    const uint8_t *peer_id, uint32_t cursor, const uim_time_point_v1_t *now,
    uint64_t *out_request_id) {
  uint64_t address = 0U, generation = 0U;
  if (runtime == NULL || manager == NULL ||
      !valid_time(runtime, now) || peer_id == NULL ||
      cursor > UINT32_MAX - UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime_running(runtime)) return UIM_ERR_INVALID_STATE;
  if (uim_identity_resolve_peer(runtime->identity, peer_id, now->nanoseconds,
                                &address, &generation)) {
    (void)address;
  } else if (runtime->routing != NULL) {
    generation = 0U;
  } else {
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  }
  return client_request_submit(runtime, manager, peer_id, generation,
      CLIENT_REQUEST_QUERY, cursor, 0U, 0U, now, out_request_id);
}

uim_status_t uim_remote_capability_invoke(
    uim_core_runtime_t *runtime, uim_remote_capability_manager_t *manager,
    const uim_remote_capability_reference_v1_t *reference,
    uint32_t operation_kind, const uim_time_point_v1_t *now,
    uint64_t *out_request_id) {
  size_t i, j;
  int supported = 0;
  if (runtime == NULL || manager == NULL || reference == NULL ||
      reference->struct_size != sizeof(*reference) ||
      reference->abi_version != UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1 ||
      reference->remote_token == 0U || reference->session_generation == 0U ||
      reference->operation_kind_count == 0U ||
      reference->operation_kind_count > UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1 ||
      !zeros64(reference->reserved, 2U) || !valid_time(runtime, now))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime_running(runtime)) return UIM_ERR_INVALID_STATE;
  if (!supported_observation(reference->capability_kind, operation_kind))
    return UIM_CORE_REMOTE_CAPABILITY_ERR_UNSUPPORTED;
  for (i = 0U; i < reference->operation_kind_count; ++i)
    if (reference->operation_kinds[i] == operation_kind) supported = 1;
  if (!supported) return UIM_CORE_REMOTE_CAPABILITY_ERR_UNSUPPORTED;
  for (i = reference->operation_kind_count;
       i < UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1; ++i)
    if (reference->operation_kinds[i] != 0U) return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < manager->reference_capacity; ++i) {
    const reference_entry_t *entry = &manager->references[i];
    if (entry->active && !expiry_passed(entry->expires_at_ns, now->nanoseconds) &&
        entry->remote_token == reference->remote_token &&
        entry->session_generation == reference->session_generation &&
        entry->capability_kind == reference->capability_kind &&
        entry->operation_kind_count == reference->operation_kind_count &&
        memcmp(entry->device_id, reference->device_id,
               UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) {
      for (j = 0U; j < reference->operation_kind_count; ++j)
        if (entry->operation_kinds[j] != reference->operation_kinds[j]) break;
      if (j == reference->operation_kind_count) break;
    }
  }
  if (i == manager->reference_capacity)
    return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
  {
    uint64_t address = 0U, session = 0U;
    if (uim_identity_resolve_peer(runtime->identity, reference->device_id,
          now->nanoseconds, &address, &session)) {
      if (session != reference->session_generation)
        return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
    } else if (runtime->routing == NULL) {
      return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
    }
  }
  return client_request_submit(runtime, manager, reference->device_id,
      reference->session_generation, CLIENT_REQUEST_INVOKE, 0U,
      reference->remote_token, operation_kind, now, out_request_id);
}

uim_status_t uim_remote_capability_retry(
    uim_core_runtime_t *runtime, uim_remote_capability_manager_t *manager,
    uint64_t request_id, const uim_time_point_v1_t *now) {
  client_request_t *request;
  if (runtime == NULL || manager == NULL || request_id == 0U ||
      !valid_time(runtime, now)) return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime_running(runtime)) return UIM_ERR_INVALID_STATE;
  request = find_client_request(manager, request_id);
  if (request == NULL) return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
  if (expiry_passed(request->expires_at_ns, now->nanoseconds)) {
    memset(request, 0, sizeof(*request));
    return UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE;
  }
  runtime->last_now = now->nanoseconds;
  runtime->has_now = 1U;
  return send_request(runtime, request);
}

uim_status_t uim_remote_capability_response_next(
    uim_remote_capability_manager_t *manager,
    uim_core_remote_capability_response_v1_t *out) {
  uim_core_remote_capability_response_v1_t value;
  uim_status_t status;
  if (manager == NULL || out == NULL || manager->faulted)
    return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1 ||
      !zeros64(out->reserved, 2U))
    return UIM_ERR_ABI_MISMATCH;
  if (manager->response_count == 0U) return UIM_CORE_RUNTIME_ERR_EMPTY;
  value = manager->responses[manager->response_head];
  status = validate_response(&value);
  if (status != UIM_OK) {
    manager->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  manager->response_head = (manager->response_head + 1U) % manager->response_capacity;
  --manager->response_count;
  *out = value;
  return UIM_OK;
}

static int valid_cache_entry_output(
    const uim_core_remote_capability_cache_entry_v1_t *entry) {
  return entry != NULL && entry->struct_size == sizeof(*entry) &&
      entry->abi_version == UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1 &&
      entry->reserved == 0U && zeros64(entry->reserved64, 2U);
}

uim_status_t uim_remote_capability_cache_count(
    const uim_core_runtime_t *runtime,
    const uim_remote_capability_manager_t *manager,
    const uim_time_point_v1_t *now, uint64_t *out_count) {
  size_t i;
  uint64_t count = 0U;
  if (runtime == NULL || manager == NULL || now == NULL || out_count == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (manager->faulted || !valid_time(runtime, now))
    return UIM_ERR_INVALID_STATE;
  for (i = 0U; i < manager->reference_capacity; ++i) {
    const reference_entry_t *entry = &manager->references[i];
    if (entry->active && !expiry_passed(entry->expires_at_ns, now->nanoseconds))
      ++count;
  }
  *out_count = count;
  return UIM_OK;
}

uim_status_t uim_remote_capability_cache_at(
    const uim_core_runtime_t *runtime,
    const uim_remote_capability_manager_t *manager,
    const uim_time_point_v1_t *now, uint64_t index,
    uim_core_remote_capability_cache_entry_v1_t *out_entry) {
  size_t i;
  uint64_t current = 0U;
  uim_core_remote_capability_cache_entry_v1_t value;
  if (runtime == NULL || manager == NULL || now == NULL || out_entry == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!valid_cache_entry_output(out_entry)) return UIM_ERR_ABI_MISMATCH;
  if (manager->faulted || !valid_time(runtime, now))
    return UIM_ERR_INVALID_STATE;
  for (i = 0U; i < manager->reference_capacity; ++i) {
    const reference_entry_t *entry = &manager->references[i];
    if (!entry->active || expiry_passed(entry->expires_at_ns, now->nanoseconds))
      continue;
    if (current++ != index) continue;
    memset(&value, 0, sizeof(value));
    value.struct_size = sizeof(value);
    value.abi_version = UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1;
    value.reference.struct_size = sizeof(value.reference);
    value.reference.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
    memcpy(value.reference.device_id, entry->device_id,
           UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
    value.reference.session_generation = entry->session_generation;
    value.reference.remote_token = entry->remote_token;
    value.reference.capability_kind = entry->capability_kind;
    value.reference.operation_kind_count = entry->operation_kind_count;
    memcpy(value.reference.operation_kinds, entry->operation_kinds,
           sizeof(value.reference.operation_kinds));
    value.observed_at_ns = entry->observed_at_ns;
    value.expires_at_ns = entry->expires_at_ns;
    value.availability =
        UIM_CORE_REMOTE_CAPABILITY_AVAILABILITY_LAST_CONFIRMED_V1;
    *out_entry = value;
    return UIM_OK;
  }
  return UIM_CORE_REMOTE_CAPABILITY_ERR_NOT_FOUND;
}
