#include "uim/core_identity.h"
#include "uim/core_resource.h"
#include "uim/core_routing.h"
#include "core_runtime_internal.h"
#include "identity_internal.h"
#include "routing_internal.h"

#include <openssl/evp.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

typedef struct allocation_state { size_t live; } allocation_state_t;
typedef struct node {
  uim_core_t *core;
  uim_core_runtime_t *runtime;
  allocation_state_t allocation;
  uint8_t id[16];
  uint8_t seed[32];
  uint8_t public_key[32];
  uint64_t address;
} node_t;

static void *allocate(void *context, size_t size, size_t alignment) {
  allocation_state_t *state = (allocation_state_t *)context;
  (void)alignment;
  void *memory = malloc(size);
  if (memory != NULL) ++state->live;
  return memory;
}

static void deallocate(void *context, void *pointer, size_t size,
                       size_t alignment) {
  allocation_state_t *state = (allocation_state_t *)context;
  (void)size;
  (void)alignment;
  if (pointer != NULL) {
    --state->live;
    free(pointer);
  }
}

static int derive_public(const uint8_t seed[32], uint8_t public_key[32]) {
  EVP_PKEY *key = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, seed, 32U);
  size_t size = 32U;
  const int ok = key != NULL &&
                 EVP_PKEY_get_raw_public_key(key, public_key, &size) == 1 &&
                 size == 32U;
  EVP_PKEY_free(key);
  return ok;
}

static int open_node(node_t *node, const uim_identity_trusted_device_v1_t *peers,
                     uint64_t peer_count, uint64_t max_neighbors,
                     uint64_t inbound_capacity,
                     uint64_t session_generation,
                     uint64_t resource_allowed_count) {
  uim_core_config_v1_t core_config = {0};
  uim_allocator_v1_t allocator = {0};
  uim_core_runtime_config_v1_t runtime_config = {0};
  uim_core_messaging_config_v1_t messaging = {0};
  uim_core_identity_config_v1_t identity = {0};
  uim_core_routing_config_v1_t routing = {0};
  uim_core_resource_config_v1_t resource = {0};
  uim_core_resource_peer_v1_t resource_peers[UIM_CORE_RESOURCE_MAX_ALLOWED_PEERS_V1] = {{0}};
  core_config.struct_size = sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &node->allocation;
  allocator.allocate = allocate;
  allocator.deallocate = deallocate;
  allocator.instance_budget_bytes = UINT64_C(1) << 20U;
  if (uim_core_create(&core_config, &allocator, &node->core) != UIM_OK ||
      uim_core_init(node->core) != UIM_OK)
    return 0;
  runtime_config.struct_size = sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = 2U;
  runtime_config.max_event_payload_bytes = 128U;
  runtime_config.timer_capacity = 1U;
  runtime_config.operation_capacity = 1U;
  runtime_config.completion_capacity = 1U;
  runtime_config.max_request_bytes = 8U;
  runtime_config.max_result_bytes = 8U;
  runtime_config.time_domain_id = 11U;
  runtime_config.epoch_id = 12U;
  if (uim_core_runtime_open(node->core, &runtime_config, &node->runtime) != UIM_OK)
    return 0;
  messaging.struct_size = sizeof(messaging);
  messaging.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  messaging.local_address = node->address;
  messaging.session_generation = session_generation;
  messaging.outbound_capacity = 1U;
  messaging.inbound_capacity = inbound_capacity;
  messaging.max_payload_bytes = UIM_CORE_MESSAGE_MAX_PAYLOAD_V1;
  if (uim_core_runtime_messaging_configure(node->runtime, &messaging) != UIM_OK)
    return 0;
  identity.struct_size = sizeof(identity);
  identity.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  memcpy(identity.local_device_id, node->id, sizeof(node->id));
  memcpy(identity.local_private_seed, node->seed, sizeof(node->seed));
  identity.max_neighbors = max_neighbors;
  identity.hello_interval_ns = 10U;
  identity.neighbor_lease_ns = 30U;
  if (uim_core_runtime_identity_configure(node->runtime, &identity, peers,
                                          peer_count) != UIM_OK)
    return 0;
  routing.struct_size = sizeof(routing);
  routing.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
  routing.route_capacity = 8U;
  routing.discovery_capacity = 8U;
  routing.pending_capacity = 8U;
  routing.duplicate_capacity = 8U;
  routing.max_hops = 8U;
  routing.route_lease_ns = 100U;
  routing.pending_timeout_ns = 100U;
  if (uim_core_runtime_routing_configure(node->runtime, &routing) != UIM_OK)
    return 0;
  if (resource_allowed_count > peer_count || resource_allowed_count >
      UIM_CORE_RESOURCE_MAX_ALLOWED_PEERS_V1) return 0;
  resource.struct_size = sizeof(resource);
  resource.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
  resource.max_in_flight = 1U;
  resource.response_capacity = 1U;
  resource.cache_capacity = 2U;
  resource.cache_ttl_ns = 10U;
  resource.request_timeout_ns = 5U;
  for (uint64_t i = 0U; i < resource_allowed_count; ++i)
    memcpy(resource_peers[i].device_id, peers[i].device_id,
           UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  if (uim_core_runtime_resource_configure(node->runtime, &resource,
          resource_peers, resource_allowed_count) != UIM_OK) return 0;
  return uim_core_start(node->core) == UIM_OK;
}

static void write_u32(unsigned char *p, uint32_t value) {
  p[0] = (unsigned char)(value >> 24U);
  p[1] = (unsigned char)(value >> 16U);
  p[2] = (unsigned char)(value >> 8U);
  p[3] = (unsigned char)value;
}

static uint32_t read_u32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
         ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static void write_u64(unsigned char *p, uint64_t value) {
  size_t i;
  for (i = 0U; i < 8U; ++i)
    p[7U - i] = (unsigned char)(value >> (i * 8U));
}

static int sign_identity_frame(node_t *signer, uint64_t source_address,
                              uint64_t destination_address,
                              uint64_t session_generation, uint64_t sequence,
                              uint32_t message_type, const void *payload,
                              size_t payload_size,
                              unsigned char *out_frame,
                              size_t out_capacity, size_t *out_size) {
  unsigned char envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  size_t envelope_size = 0U;
  if (out_frame == NULL || out_size == NULL ||
      out_capacity < UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 ||
      uim_identity_sign(signer->runtime->identity, source_address,
          destination_address, session_generation, sequence, message_type,
          payload, payload_size, envelope, sizeof(envelope),
          &envelope_size) != UIM_OK ||
      envelope_size > out_capacity - UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1)
    return 0;
  memset(out_frame, 0, UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1);
  memcpy(out_frame, "UIM1", 4U);
  out_frame[5] = (unsigned char)UIM_CORE_MESSAGE_WIRE_VERSION_1;
  out_frame[7] = (unsigned char)UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1;
  write_u32(out_frame + 8U, UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1);
  write_u64(out_frame + 16U, source_address);
  write_u64(out_frame + 24U, destination_address);
  write_u64(out_frame + 32U, session_generation);
  write_u64(out_frame + 40U, sequence);
  write_u32(out_frame + 48U, (uint32_t)envelope_size);
  memcpy(out_frame + UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1, envelope,
         envelope_size);
  *out_size = UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + envelope_size;
  OPENSSL_cleanse(envelope, sizeof(envelope));
  return 1;
}

static uim_time_point_v1_t at(uint64_t ns);

static uim_status_t relay_inner(node_t *relay, node_t *target,
                               const unsigned char *inner, size_t inner_size,
                               uint8_t subtype, uint64_t now_ns) {
  unsigned char transit[12U + UIM_CORE_MESSAGE_MAX_FRAME_V1] = {0};
  unsigned char frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  size_t frame_size = 0U;
  uim_core_message_id_v1_t id = {0};
  uim_time_point_v1_t now = at(now_ns);
  write_u32(transit + 8U, (uint32_t)inner_size);
  memcpy(transit, "URT1", 4U);
  transit[4] = subtype;
  transit[5] = 8U;
  memcpy(transit + 12U, inner, inner_size);
  if (uim_core_runtime_message_sign_frame(relay->runtime, target->address,
          UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1, transit,
          12U + inner_size, frame, sizeof(frame), &frame_size, &id) != UIM_OK)
    return UIM_ERR_INTERNAL;
  return uim_core_runtime_message_deliver_at(target->runtime, frame,
      frame_size, &now);
}

static uim_time_point_v1_t at(uint64_t ns) {
  uim_time_point_v1_t now = {0};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = 11U;
  now.epoch_id = 12U;
  now.nanoseconds = ns;
  return now;
}

static int take_frame(node_t *node, unsigned char *frame, uint64_t *size) {
  uim_core_message_view_v1_t view = {0};
  uim_core_message_id_v1_t id = {0};
  uint64_t required = 0U;
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  if (uim_core_runtime_message_outbound_peek(node->runtime, &view, frame,
          UIM_CORE_MESSAGE_MAX_FRAME_V1, &required) != UIM_OK)
    return 0;
  id.source_address = view.source_address;
  id.session_generation = view.session_generation;
  id.sequence = view.sequence;
  if (uim_core_runtime_message_outbound_consume(node->runtime, &id) != UIM_OK)
    return 0;
  *size = required;
  return 1;
}

static int neighbor_count(node_t *node, uint64_t ns, uint64_t expected) {
  uim_time_point_v1_t now = at(ns);
  uint64_t count = UINT64_MAX;
  return uim_core_runtime_identity_neighbor_count(node->runtime, &now, &count) ==
             UIM_OK && count == expected;
}

static int close_node(node_t *node) {
  if (uim_core_runtime_quiesce(node->runtime) != UIM_OK ||
      uim_core_request_stop(node->core) != UIM_OK ||
      uim_core_runtime_close(&node->runtime) != UIM_OK ||
      uim_core_destroy(&node->core) != UIM_OK)
    return 0;
  return node->allocation.live == 0U;
}

static uim_status_t poll_routes(node_t *node, uint64_t now_ns) {
  size_t work_used = 0U;
  int immediate = 0, deadline_valid = 0;
  uint64_t deadline = 0U;
  return uim_routing_poll(node->runtime, node->runtime->routing, now_ns, 1U,
      &work_used, &immediate, &deadline_valid, &deadline);
}

int main(void) {
  node_t a = {0}, b = {0}, c = {0}, a_new = {0};
  uim_identity_trusted_device_v1_t trust_a = {0};
  uim_identity_trusted_device_v1_t trust_b[2] = {{0}, {0}};
  uim_core_identity_neighbor_v1_t neighbor = {0};
  uim_core_authenticated_message_view_v1_t auth_view = {0};
  uim_core_message_view_v1_t raw_view = {0};
  uim_core_message_id_v1_t id = {0};
  uim_time_point_v1_t now;
  unsigned char a_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char b_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char c_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char tampered[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char received[64] = {0};
  uint64_t a_size = 0U, b_size = 0U, c_size = 0U, required = 0U;
  uint64_t local_id;
  const char body[] = "bounded authenticated payload";

  CHECK(uim_core_identity_abi_version() == UIM_CORE_IDENTITY_ABI_VERSION_1);
  a.address = 11U; b.address = 22U; c.address = 33U;
  a.id[15] = 1U; b.id[15] = 2U; c.id[15] = 3U;
  for (size_t i = 0U; i < 32U; ++i) {
    a.seed[i] = (uint8_t)(i + 1U);
    b.seed[i] = (uint8_t)(i + 33U);
    c.seed[i] = (uint8_t)(i + 65U);
  }
  CHECK(derive_public(a.seed, a.public_key));
  CHECK(derive_public(b.seed, b.public_key));
  CHECK(derive_public(c.seed, c.public_key));
  memcpy(trust_a.device_id, b.id, 16U);
  memcpy(trust_a.public_key, b.public_key, 32U);
  memcpy(trust_b[0].device_id, a.id, 16U);
  memcpy(trust_b[0].public_key, a.public_key, 32U);
  memcpy(trust_b[1].device_id, c.id, 16U);
  memcpy(trust_b[1].public_key, c.public_key, 32U);
  CHECK(open_node(&a, &trust_a, 1U, 1U, 8U, 7U, 1U));
  CHECK(open_node(&b, trust_b, 2U, 2U, 1U, 7U, 1U));
  CHECK(open_node(&c, NULL, 0U, 0U, 8U, 7U, 0U));

  CHECK(uim_core_runtime_message_send(a.runtime, b.address, 70U, "x", 1U,
                                      &id) ==
        UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR);
  CHECK(uim_core_runtime_identity_poll(a.runtime, &(uim_time_point_v1_t){
      sizeof(uim_time_point_v1_t), UIM_CORE_RUNTIME_ABI_VERSION_1,
      11U, 12U, 0U, 0U, {0U, 0U}}) == UIM_OK);
  CHECK(uim_core_runtime_identity_poll(b.runtime, &(uim_time_point_v1_t){
      sizeof(uim_time_point_v1_t), UIM_CORE_RUNTIME_ABI_VERSION_1,
      11U, 12U, 0U, 0U, {0U, 0U}}) == UIM_OK);
  CHECK(take_frame(&a, a_frame, &a_size));
  CHECK(take_frame(&b, b_frame, &b_size));
  now = at(1U);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) ==
        UIM_OK);
  CHECK(uim_core_runtime_message_deliver_at(a.runtime, b_frame, b_size, &now) ==
        UIM_OK);
  CHECK(neighbor_count(&a, 1U, 1U) && neighbor_count(&b, 1U, 1U));
  neighbor.struct_size = sizeof(neighbor);
  neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  CHECK(uim_core_runtime_identity_neighbor_at(a.runtime, &now, 0U, &neighbor) ==
        UIM_OK);
  CHECK(memcmp(neighbor.device_id, b.id, 16U) == 0 &&
        neighbor.transport_address == b.address &&
        neighbor.session_generation == 7U && neighbor.expires_at_ns == 31U);

  CHECK(uim_core_runtime_identity_poll(c.runtime, &(uim_time_point_v1_t){
      sizeof(uim_time_point_v1_t), UIM_CORE_RUNTIME_ABI_VERSION_1,
      11U, 12U, 1U, 0U, {0U, 0U}}) == UIM_OK);
  CHECK(take_frame(&c, c_frame, &c_size));
  now = at(2U);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size, &now) == UIM_OK);
  CHECK(neighbor_count(&b, 2U, 2U));


  CHECK(uim_core_runtime_message_send(a.runtime, b.address, 71U, body,
                                      sizeof(body), &id) == UIM_OK);
  CHECK(take_frame(&a, a_frame, &a_size));
  memcpy(tampered, a_frame, (size_t)a_size);
  tampered[UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 32U] ^= 1U;
  now = at(3U);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, tampered, a_size, &now) ==
        UIM_CORE_IDENTITY_ERR_AUTHENTICATION);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) ==
        UIM_OK);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) ==
        UIM_CORE_IDENTITY_ERR_REPLAY);
  raw_view.struct_size = sizeof(raw_view);
  raw_view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  CHECK(uim_core_runtime_message_receive(b.runtime, &raw_view, received,
                                         sizeof(received), &required) ==
        UIM_CORE_IDENTITY_ERR_AUTH_REQUIRED);
  auth_view.struct_size = sizeof(auth_view);
  auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  CHECK(uim_core_runtime_authenticated_message_receive(
            b.runtime, &auth_view, received, 2U, &required) ==
        UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL);
  CHECK(required == sizeof(body));
  auth_view.struct_size = sizeof(auth_view);
  auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  CHECK(uim_core_runtime_authenticated_message_receive(
            b.runtime, &auth_view, received, sizeof(received), &required) ==
        UIM_OK);
  CHECK(auth_view.message_type == 71U &&
        memcmp(auth_view.source_device_id, a.id, 16U) == 0 &&
        auth_view.source_address == a.address && required == sizeof(body) &&
        memcmp(received, body, sizeof(body)) == 0);

  CHECK(uim_core_runtime_message_send(a.runtime, b.address, 72U, "older", 6U,
                                      &id) == UIM_OK);
  CHECK(take_frame(&a, a_frame, &a_size));
  CHECK(uim_core_runtime_message_send(a.runtime, b.address, 72U, "newer", 6U,
                                      &id) == UIM_OK);
  CHECK(take_frame(&a, b_frame, &b_size));
  now = at(4U);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, b_frame, b_size, &now) ==
        UIM_OK);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) ==
        UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
  auth_view.struct_size = sizeof(auth_view);
  auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  CHECK(uim_core_runtime_authenticated_message_receive(
            b.runtime, &auth_view, received, sizeof(received), &required) ==
        UIM_OK);
  CHECK(memcmp(received, "newer", 6U) == 0);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) ==
        UIM_OK);
  auth_view.struct_size = sizeof(auth_view);
  auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  CHECK(uim_core_runtime_authenticated_message_receive(
            b.runtime, &auth_view, received, sizeof(received), &required) ==
        UIM_OK);
  CHECK(memcmp(received, "older", 6U) == 0);

  /* Resource snapshots are taken from the real Core, exchanged only over
     authenticated Identity messages, and cached for a local bounded lease. */
  {
    uim_core_resource_snapshot_v1_t snapshot = {0};
    uim_core_resource_response_v1_t response = {0};
    uim_core_resource_cache_entry_v1_t cached = {0};
    unsigned char resource_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    uint64_t resource_frame_size = 0U;
    uint64_t request = 0U, cache_count = UINT64_MAX;
    snapshot.struct_size = sizeof(snapshot);
    snapshot.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
    now = at(5U);
    CHECK(uim_core_runtime_resource_snapshot(a.runtime, &now, &snapshot) == UIM_OK);
    CHECK(snapshot.runtime_state == UIM_STATE_RUNNING &&
          snapshot.memory_budget_bytes == (UINT64_C(1) << 20U) &&
          snapshot.memory_committed_bytes <= snapshot.memory_budget_bytes &&
          snapshot.memory_available_bytes ==
              snapshot.memory_budget_bytes - snapshot.memory_committed_bytes &&
          snapshot.operation_capacity == 1U && snapshot.completion_capacity == 1U);
    CHECK(uim_core_runtime_resource_query(a.runtime, b.id, &now, &request) == UIM_OK && request != 0U);
    CHECK(take_frame(&a, a_frame, &a_size));
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) == UIM_OK);
    CHECK(b.runtime->last_now == now.nanoseconds);
    CHECK(take_frame(&b, resource_frame, &resource_frame_size));
    CHECK(uim_core_runtime_message_deliver_at(a.runtime, resource_frame,
        resource_frame_size, &now) == UIM_OK);
    response.struct_size = sizeof(response);
    response.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
    CHECK(uim_core_runtime_resource_response_next(a.runtime, &response) == UIM_OK);
    CHECK(response.status == UIM_CORE_RESOURCE_STATUS_OK && response.request_id == request &&
          response.source_session_generation == 7U &&
          memcmp(response.source_device_id, b.id, sizeof(b.id)) == 0 &&
          response.snapshot.operation_capacity == 1U);
    CHECK(uim_core_runtime_resource_cache_count(a.runtime, &now, &cache_count) == UIM_OK &&
          cache_count == 1U);
    cached.struct_size = sizeof(cached);
    cached.abi_version = UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1;
    CHECK(uim_core_runtime_resource_cache_at(a.runtime, &now, 0U, &cached) == UIM_OK &&
          cached.availability == UIM_CORE_RESOURCE_AVAILABILITY_LAST_CONFIRMED_V1 &&
          cached.expires_at_ns == 15U && cached.snapshot.memory_budget_bytes ==
              (UINT64_C(1) << 20U));
    /* A correctly authenticated result from an old requester session cannot
       complete a request owned by the current session generation. */
    {
      unsigned char response_payload[UIM_CORE_RESOURCE_MAX_QUERY_PAYLOAD_V1];
      unsigned char stale_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
      size_t stale_frame_size = 0U;
      uim_identity_message_info_t decoded;
      uim_core_message_id_v1_t stale_id = {0};
      CHECK(uim_core_runtime_resource_query(a.runtime, b.id, &now, &request) == UIM_OK);
      CHECK(take_frame(&a, a_frame, &a_size));
      CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) == UIM_OK);
      CHECK(take_frame(&b, resource_frame, &resource_frame_size));
      CHECK(uim_identity_unpack(resource_frame + UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
          (size_t)resource_frame_size - UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
          &decoded) == UIM_OK);
      CHECK(decoded.message_type == UIM_CORE_MESSAGE_TYPE_RESOURCE_RESULT_V1 &&
            decoded.payload_size == sizeof(response_payload));
      memcpy(response_payload, decoded.payload, sizeof(response_payload));
      write_u64(response_payload + 12U, 6U);
      CHECK(uim_core_runtime_message_sign_frame(b.runtime, a.address,
          UIM_CORE_MESSAGE_TYPE_RESOURCE_RESULT_V1, response_payload,
          sizeof(response_payload), stale_frame, sizeof(stale_frame),
          &stale_frame_size, &stale_id) == UIM_OK);
      CHECK(uim_core_runtime_message_deliver_at(a.runtime, stale_frame,
          stale_frame_size, &now) == UIM_OK);
      response.struct_size = sizeof(response);
      response.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
      CHECK(uim_core_runtime_resource_response_next(a.runtime, &response) ==
            UIM_CORE_RUNTIME_ERR_EMPTY);
      /* The uncompleted request remains bounded and resolves as UNKNOWN. */
      now = at(10U);
      {
        uim_core_poll_result_v1_t poll = {0};
        poll.struct_size = sizeof(poll); poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
        poll.next_wake.struct_size = sizeof(poll.next_wake);
        poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
        CHECK(uim_core_runtime_poll(a.runtime, &now, 1U, &poll) == UIM_OK);
      }
      CHECK(uim_core_runtime_resource_response_next(a.runtime, &response) == UIM_OK &&
            response.status == UIM_CORE_RESOURCE_STATUS_TIMEOUT &&
            response.request_id == request);
      now = at(15U);
    }
    now = at(15U);
    CHECK(uim_core_runtime_resource_cache_count(a.runtime, &now, &cache_count) == UIM_OK &&
          cache_count == 0U);
    now = at(16U);
    CHECK(uim_core_runtime_resource_query(a.runtime, b.id, &now, &request) == UIM_OK);
    CHECK(a.runtime->last_now == now.nanoseconds);
    /* The transport consumes but drops this bounded query; Poll reports an
       unknown timeout without retaining the outbound frame forever. */
    CHECK(take_frame(&a, a_frame, &a_size));
    /* With the only bounded query slot reserved, a second query is rejected. */
    CHECK(uim_core_runtime_resource_query(a.runtime, b.id, &now, &local_id) ==
          UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
    now = at(21U);
    {
      uim_core_poll_result_v1_t poll = {0};
      poll.struct_size = sizeof(poll); poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
      poll.next_wake.struct_size = sizeof(poll.next_wake);
      poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
      CHECK(uim_core_runtime_poll(a.runtime, &now, 1U, &poll) == UIM_OK);
    }
    CHECK(uim_core_runtime_resource_query(a.runtime, b.id, &now, &request) ==
          UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
    response.struct_size = sizeof(response);
    response.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
    CHECK(uim_core_runtime_resource_response_next(a.runtime, &response) == UIM_OK &&
          response.status == UIM_CORE_RESOURCE_STATUS_TIMEOUT &&
          response.request_id == request && response.source_session_generation == 0U);
    /* The local allowlist is default-deny even if a peer is trusted for Identity. */
    CHECK(uim_core_runtime_resource_query(a.runtime, c.id, &now, &request) ==
          UIM_CORE_RESOURCE_ERR_ACCESS_DENIED);
  }

  /* An authenticated, trusted but non-allowlisted C receives explicit DENIED. */
  {
    unsigned char query[UIM_CORE_RESOURCE_QUERY_BYTES_V1] = {0};
    unsigned char frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    unsigned char denied_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    size_t frame_size = 0U;
    uint64_t denied_size = 0U;
    uim_core_message_id_v1_t frame_id = {0};
    uim_identity_message_info_t info;
    write_u32(query, 1U); write_u64(query + 4U, 99U); write_u64(query + 12U, 7U);
    CHECK(uim_core_runtime_message_sign_frame(c.runtime, b.address,
        UIM_CORE_MESSAGE_TYPE_RESOURCE_QUERY_V1, query, sizeof(query),
        frame, sizeof(frame), &frame_size, &frame_id) == UIM_OK);
    now = at(22U);
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, frame, frame_size, &now) == UIM_OK);
    CHECK(take_frame(&b, denied_frame, &denied_size));
    CHECK(uim_identity_unpack(denied_frame + UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
        (size_t)denied_size - UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1, &info) == UIM_OK);
    CHECK(info.message_type == UIM_CORE_MESSAGE_TYPE_RESOURCE_RESULT_V1 &&
          info.payload_size == UIM_CORE_RESOURCE_MAX_QUERY_PAYLOAD_V1 &&
          read_u32(info.payload + 20U) == UIM_CORE_RESOURCE_STATUS_DENIED);
    /* A signature from the authenticated session cannot claim another
       requester generation inside the resource protocol payload. */
    write_u64(query + 4U, 100U); write_u64(query + 12U, 8U);
    CHECK(uim_core_runtime_message_sign_frame(c.runtime, b.address,
        UIM_CORE_MESSAGE_TYPE_RESOURCE_QUERY_V1, query, sizeof(query),
        frame, sizeof(frame), &frame_size, &frame_id) == UIM_OK);
    now = at(23U);
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, frame, frame_size, &now) ==
          UIM_ERR_INVALID_ARGUMENT);
    CHECK(!take_frame(&b, denied_frame, &denied_size));
  }


  now = at(31U);
  CHECK(neighbor_count(&b, 31U, 1U));
  now.time_domain_id++;
  local_id = UINT64_MAX;
  CHECK(uim_core_runtime_identity_neighbor_count(b.runtime, &now, &local_id) ==
        UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH);
  CHECK(local_id == UINT64_MAX);
  now = at(31U);
  CHECK(uim_core_runtime_identity_poll(a.runtime, &now) == UIM_OK);
  CHECK(take_frame(&a, a_frame, &a_size));
  now = at(32U);
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size, &now) ==
        UIM_OK);
  CHECK(neighbor_count(&b, 32U, 1U));
  { uim_status_t replay_status = uim_core_runtime_message_deliver_at(b.runtime, b_frame, b_size, &now);
    if (replay_status != UIM_CORE_IDENTITY_ERR_REPLAY)
      fprintf(stderr, "expected replay got=%d\\n", replay_status);
    CHECK(replay_status == UIM_CORE_IDENTITY_ERR_REPLAY); }

  /* Origin verification must bind a currently direct peer to its observed
     transport address, and nested origin/relay acceptance commits must merge
     their replay windows instead of replacing one another. */
  {
    unsigned char origin_envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
    size_t origin_size = 0U;
    uim_identity_message_info_t origin_info;
    uim_identity_acceptance_t first_acceptance, second_acceptance;
    const unsigned char payload = 0x5aU;
    now = at(33U);
    CHECK(uim_core_runtime_identity_poll(b.runtime, &now) == UIM_OK);
    CHECK(take_frame(&b, c_frame, &c_size));
    CHECK(uim_core_runtime_message_deliver_at(a.runtime, c_frame, c_size,
        &now) == UIM_OK);
    CHECK(uim_identity_sign(b.runtime->identity, 44U, a.address, 7U,
        1000U, 73U, &payload, 1U, origin_envelope,
        sizeof(origin_envelope), &origin_size) == UIM_OK);
    CHECK(uim_identity_verify_origin(a.runtime->identity, 44U, a.address,
        7U, 1000U, origin_envelope, origin_size, now.nanoseconds,
        &origin_info, &first_acceptance) ==
        UIM_CORE_IDENTITY_ERR_AUTHENTICATION);
    CHECK(uim_identity_sign(b.runtime->identity, b.address, a.address, 7U,
        1000U, 73U, &payload, 1U, origin_envelope,
        sizeof(origin_envelope), &origin_size) == UIM_OK);
    CHECK(uim_identity_verify_origin(a.runtime->identity, b.address,
        a.address, 7U, 1000U, origin_envelope, origin_size,
        now.nanoseconds, &origin_info, &first_acceptance) == UIM_OK);
    unsigned char next_envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
    size_t next_size = 0U;
    CHECK(uim_identity_sign(b.runtime->identity, b.address, a.address, 7U,
        1001U, 73U, &payload, 1U, next_envelope,
        sizeof(next_envelope), &next_size) == UIM_OK);
    CHECK(uim_identity_verify_origin(a.runtime->identity, b.address,
        a.address, 7U, 1001U, next_envelope, next_size,
        now.nanoseconds, &origin_info, &second_acceptance) == UIM_OK);
    uim_identity_commit(a.runtime->identity, &first_acceptance);
    uim_identity_commit(a.runtime->identity, &second_acceptance);
    now = at(34U);
    CHECK(uim_identity_verify_origin(a.runtime->identity, b.address,
        a.address, 7U, 1000U, origin_envelope, origin_size,
        now.nanoseconds, &origin_info, &first_acceptance) ==
        UIM_CORE_IDENTITY_ERR_REPLAY);
  }

  /* End-to-end routed fields remain signed even when a trusted relay signs a
     fresh, valid per-hop envelope around the modified inner frame. */
  {
    unsigned char application[20U + 4U] = {0};
    unsigned char inner[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    unsigned char modified[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    size_t inner_size = 0U;
    uim_core_message_id_v1_t signed_id = {0};
    const size_t tamper_offsets[] = {
        UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 8U,
        UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 32U,
        UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 32U + 16U,
        UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 32U + 20U,
        16U, 32U, 40U};
    uim_time_point_v1_t c_now = at(34U);
    CHECK(uim_core_runtime_identity_poll(c.runtime, &c_now) == UIM_OK);
    CHECK(take_frame(&c, c_frame, &c_size));
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size,
        &c_now) == UIM_OK);
    memcpy(application, b.id, sizeof(b.id));
    write_u32(application + 16U, 74U);
    memcpy(application + 20U, "safe", 4U);
    CHECK(uim_core_runtime_message_sign_frame(a.runtime,
        UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1,
        UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1, application,
        sizeof(application), inner, sizeof(inner), &inner_size,
        &signed_id) == UIM_OK);
    for (size_t i = 0U; i < sizeof(tamper_offsets) / sizeof(tamper_offsets[0]);
         ++i) {
      memcpy(modified, inner, inner_size);
      modified[tamper_offsets[i]] ^= 1U;
      CHECK(relay_inner(&c, &b, modified, inner_size, 2U, 35U + i) != UIM_OK);
    }
    auth_view.struct_size = sizeof(auth_view);
    auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
    CHECK(uim_core_runtime_authenticated_message_receive(b.runtime, &auth_view,
        received, sizeof(received), &required) == UIM_CORE_RUNTIME_ERR_EMPTY);

    CHECK(uim_core_runtime_routed_message_send(a.runtime, b.id, 75U,
        "id-target", 9U, &id) == UIM_OK);
    CHECK(poll_routes(&a, 44U) == UIM_OK);
    CHECK(take_frame(&a, a_frame, &a_size));
    now = at(44U);
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size,
        &now) == UIM_OK);
    auth_view.struct_size = sizeof(auth_view);
    auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
    CHECK(uim_core_runtime_authenticated_message_receive(b.runtime, &auth_view,
        received, sizeof(received), &required) == UIM_OK);
    CHECK(auth_view.message_type == 75U && required == 9U &&
          memcmp(received, "id-target", 9U) == 0 &&
          memcmp(auth_view.source_device_id, a.id, 16U) == 0);

    /* One bounded responder retry handles an outbound queue that remains full
       through the first reply deadline; the same authenticated discovery is
       checked again without redelivering its application payload. */
    CHECK(uim_core_runtime_message_send(b.runtime, c.address, 77U, "fill", 4U,
        &id) == UIM_OK);
    CHECK(relay_inner(&c, &b, inner, inner_size, 1U, 55U) == UIM_OK);
    auth_view.struct_size = sizeof(auth_view);
    auth_view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
    CHECK(uim_core_runtime_authenticated_message_receive(b.runtime, &auth_view,
        received, sizeof(received), &required) == UIM_OK);
    CHECK(required == 4U && memcmp(received, "safe", 4U) == 0);
    CHECK(poll_routes(&b, 56U) == UIM_OK);
    CHECK(poll_routes(&b, 155U) == UIM_OK);
    c_now = at(160U);
    CHECK(uim_core_runtime_identity_poll(c.runtime, &c_now) == UIM_OK);
    CHECK(take_frame(&c, c_frame, &c_size));
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size,
        &c_now) == UIM_OK);
    CHECK(relay_inner(&c, &b, inner, inner_size, 1U, 161U) == UIM_OK);
    CHECK(uim_core_runtime_authenticated_message_receive(b.runtime, &auth_view,
        received, sizeof(received), &required) == UIM_CORE_RUNTIME_ERR_EMPTY);
    CHECK(take_frame(&b, b_frame, &b_size));
    CHECK(poll_routes(&b, 162U) == UIM_OK);
    CHECK(take_frame(&b, b_frame, &b_size));
    {
      uim_identity_message_info_t sent_reply;
      CHECK(uim_identity_unpack(b_frame +
          UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
          (size_t)b_size - UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
          &sent_reply) == UIM_OK);
      CHECK(sent_reply.message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 &&
            sent_reply.payload_size >= 12U && sent_reply.payload[4] == 3U);
    }
    CHECK(relay_inner(&c, &b, inner, inner_size, 1U, 163U) == UIM_OK);
    CHECK(!take_frame(&b, b_frame, &b_size));
    {
      uim_core_routing_metrics_v1_t retry_metrics = {0};
      retry_metrics.struct_size = sizeof(retry_metrics);
      retry_metrics.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &retry_metrics) ==
            UIM_OK);
      CHECK(retry_metrics.pending_count == 0U);
    }
    c_now = at(250U);
    CHECK(uim_core_runtime_identity_poll(c.runtime, &c_now) == UIM_OK);
    CHECK(take_frame(&c, c_frame, &c_size));
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size,
        &c_now) == UIM_OK);
    CHECK(poll_routes(&b, 256U) == UIM_OK);
    b.runtime->last_now = 260U;
    b.runtime->has_now = 1U;

    /* A route proof from an old source session is rejected even when its
       request nonce matches an outstanding discovery. */
    {
      uim_time_point_v1_t refresh_now = at(260U);
      uim_time_point_v1_t advance_now = at(300U);
      uim_identity_message_info_t info;
      uim_identity_acceptance_t acceptance;
      unsigned char advance_envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
      unsigned char proof_payload[48U] = {0};
      unsigned char proof_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
      size_t advance_size = 0U, proof_size = 0U;
      uim_core_message_id_v1_t request_id = {0};
      uim_core_routing_metrics_v1_t before = {0}, after = {0};
      const unsigned char marker = 0x5aU;

      CHECK(uim_core_runtime_identity_poll(a.runtime, &refresh_now) == UIM_OK);
      CHECK(take_frame(&a, a_frame, &a_size));
      CHECK(uim_core_runtime_message_deliver_at(b.runtime, a_frame, a_size,
          &refresh_now) == UIM_OK);
      a_new.address = a.address;
      memcpy(a_new.id, a.id, sizeof(a.id));
      memcpy(a_new.seed, a.seed, sizeof(a.seed));
      CHECK(derive_public(a_new.seed, a_new.public_key));
      CHECK(open_node(&a_new, &trust_a, 1U, 1U, 1U, 8U, 1U));
      CHECK(uim_identity_sign(a_new.runtime->identity, a_new.address,
          b.address, 8U, 1U, 78U, &marker, sizeof(marker), advance_envelope,
          sizeof(advance_envelope), &advance_size) == UIM_OK);
      CHECK(uim_identity_verify_origin(b.runtime->identity, a.address,
          b.address, 8U, 1U, advance_envelope, advance_size, 261U,
          &info, &acceptance) == UIM_OK);
      uim_identity_commit(b.runtime->identity, &acceptance);

      CHECK(uim_core_runtime_identity_poll(b.runtime, &advance_now) == UIM_OK);
      CHECK(take_frame(&b, b_frame, &b_size));
      c_now = at(300U);
      CHECK(uim_core_runtime_identity_poll(c.runtime, &c_now) == UIM_OK);
      CHECK(take_frame(&c, c_frame, &c_size));
      CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size,
          &c_now) == UIM_OK);
      CHECK(uim_core_runtime_routed_message_send(b.runtime, a.id, 79U,
          "await-proof", 12U, &request_id) == UIM_OK);

      memcpy(proof_payload, b.id, 16U);
      write_u64(proof_payload + 16U, request_id.session_generation);
      write_u64(proof_payload + 24U, request_id.sequence);
      memcpy(proof_payload + 32U, a.id, 16U);
      CHECK(sign_identity_frame(&a, a.address,
          UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1, 7U, 2000U,
          UINT32_C(0x7fff0013), proof_payload, sizeof(proof_payload),
          proof_frame, sizeof(proof_frame), &proof_size));
      before.struct_size = sizeof(before);
      before.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &before) == UIM_OK);
      CHECK(before.discovery_count != 0U && before.pending_count != 0U);
      CHECK(relay_inner(&c, &b, proof_frame, proof_size, 3U, 301U) ==
            UIM_CORE_IDENTITY_ERR_REPLAY);
      after.struct_size = sizeof(after);
      after.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &after) == UIM_OK);
      CHECK(after.route_count == before.route_count);
      OPENSSL_cleanse(advance_envelope, sizeof(advance_envelope));
      OPENSSL_cleanse(proof_payload, sizeof(proof_payload));
      OPENSSL_cleanse(proof_frame, sizeof(proof_frame));
    }

    /* A trusted relay cannot publish a route proof for a different Device ID,
       even with a valid signature and matching origin request nonce. */
    {
      uint8_t unknown_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES] = {0};
      uint8_t local_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
      unsigned char proof[48U] = {0};
      unsigned char proof_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
      size_t proof_size = 0U;
      uim_core_message_id_v1_t request_id = {0};
      uim_core_routing_metrics_v1_t before = {0}, after = {0};
      unknown_id[15] = 0xeeU;
      CHECK(uim_identity_local_device_id(b.runtime->identity, local_id));
      CHECK(uim_core_runtime_routed_message_send(b.runtime, unknown_id, 76U,
          "pending", 7U, &request_id) == UIM_OK);
      memcpy(proof, local_id, 16U);
      for (size_t j = 0U; j < 8U; ++j) {
        proof[23U - j] = (unsigned char)(request_id.session_generation >> (j*8U));
        proof[31U - j] = (unsigned char)(request_id.sequence >> (j*8U));
      }
      memcpy(proof + 32U, unknown_id, 16U);
      before.struct_size = sizeof(before);
      before.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &before) == UIM_OK);
      CHECK(uim_core_runtime_message_sign_frame(c.runtime,
          UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1, UINT32_C(0x7fff0013),
          proof, sizeof(proof), proof_frame, sizeof(proof_frame), &proof_size,
          &id) == UIM_OK);
      CHECK(relay_inner(&c, &b, proof_frame, proof_size, 3U, 302U) ==
            UIM_ERR_INVALID_ARGUMENT);
      after.struct_size = sizeof(after);
      after.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &after) == UIM_OK);
      CHECK(after.route_count == before.route_count);
      /* A self-authenticating proof with the wrong request sequence is also
         ignored and must not install the claimed logical destination. */
      memcpy(proof + 32U, c.id, 16U);
      proof[31U] ^= 1U;
      CHECK(uim_core_runtime_message_sign_frame(c.runtime,
          UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1, UINT32_C(0x7fff0013),
          proof, sizeof(proof), proof_frame, sizeof(proof_frame), &proof_size,
          &id) == UIM_OK);
      CHECK(relay_inner(&c, &b, proof_frame, proof_size, 3U, 303U) == UIM_OK);
      after.struct_size = sizeof(after);
      after.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &after) == UIM_OK);
      CHECK(after.route_count == before.route_count);
      for (size_t i = 0U; i < 16U; ++i)
        CHECK(poll_routes(&b, 5000U) == UIM_OK);
      after.struct_size = sizeof(after);
      after.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      CHECK(uim_core_runtime_routing_metrics(b.runtime, &after) == UIM_OK);
      CHECK(after.pending_count == 0U && after.discovery_count == 0U);
    }
  }

  /* A relay cannot use a tuple-only local duplicate match to bypass inner
     origin authentication. It reuses a real locally signed frame's tuple but
     alters bytes before wrapping them in its own trusted envelope. */
  {
    uim_identity_message_info_t transit_info;
    unsigned char inner[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    unsigned char modified[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    size_t inner_size = 0U;
    uim_time_point_v1_t forged_now = at(5001U);
    CHECK(uim_core_runtime_identity_wake(c.runtime, &forged_now) == UIM_OK);
    while (take_frame(&a, a_frame, &a_size)) {}
    while (take_frame(&b, b_frame, &b_size)) {}
    CHECK(take_frame(&c, c_frame, &c_size));
    CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size,
        &forged_now) == UIM_OK);
    b.runtime->last_now = forged_now.nanoseconds;
    b.runtime->has_now = 1U;
    CHECK(uim_core_runtime_routed_message_send(b.runtime, c.id, 76U,
        "local-frame", 11U, &id) == UIM_OK);
    CHECK(poll_routes(&b, 5002U) == UIM_OK);
    CHECK(take_frame(&b, b_frame, &b_size));
    CHECK(uim_identity_unpack(b_frame + UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
        (size_t)b_size - UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1,
        &transit_info) == UIM_OK);
    CHECK(transit_info.message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 &&
          transit_info.payload_size >= 12U &&
          memcmp(transit_info.payload, "URT1", 4U) == 0);
    inner_size = read_u32(transit_info.payload + 8U);
    CHECK(inner_size > 0U && inner_size <= sizeof(inner) &&
          inner_size == transit_info.payload_size - 12U);
    memcpy(inner, transit_info.payload + 12U, inner_size);
    memcpy(modified, inner, inner_size);
    modified[UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 32U] ^= 1U;
    CHECK(relay_inner(&c, &b, modified, inner_size, 2U, 5002U) ==
          UIM_CORE_IDENTITY_ERR_AUTHENTICATION);
  }

  /* Routing poll may advance pending discovery into the bounded message
     outbox; drain the simulated link before asserting orderly teardown. */
  while (take_frame(&a, a_frame, &a_size)) {}
  while (take_frame(&b, b_frame, &b_size)) {}
  while (take_frame(&c, c_frame, &c_size)) {}
  while (take_frame(&a_new, a_frame, &a_size)) {}
  CHECK(close_node(&a));
  CHECK(close_node(&b));
  CHECK(close_node(&c));
  CHECK(close_node(&a_new));
  puts("CORE identity: Ed25519 trust, signed discovery, replay window and bounded message ownership passed");
  return 0;
}
