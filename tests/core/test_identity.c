#include "uim/core_identity.h"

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
                     uint64_t inbound_capacity) {
  uim_core_config_v1_t core_config = {0};
  uim_allocator_v1_t allocator = {0};
  uim_core_runtime_config_v1_t runtime_config = {0};
  uim_core_messaging_config_v1_t messaging = {0};
  uim_core_identity_config_v1_t identity = {0};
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
  messaging.session_generation = 7U;
  messaging.outbound_capacity = 8U;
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
  return uim_core_start(node->core) == UIM_OK;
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

int main(void) {
  node_t a = {0}, b = {0}, c = {0};
  uim_identity_trusted_device_v1_t trust_a = {0}, trust_b = {0};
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
  memcpy(trust_b.device_id, a.id, 16U);
  memcpy(trust_b.public_key, a.public_key, 32U);
  CHECK(open_node(&a, &trust_a, 1U, 1U, 8U));
  CHECK(open_node(&b, &trust_b, 1U, 1U, 1U));
  CHECK(open_node(&c, NULL, 0U, 0U, 8U));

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
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, c_frame, c_size, &now) ==
        UIM_CORE_IDENTITY_ERR_AUTHENTICATION);
  CHECK(neighbor_count(&b, 2U, 1U));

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

  now = at(31U);
  CHECK(neighbor_count(&b, 31U, 0U));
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
  CHECK(uim_core_runtime_message_deliver_at(b.runtime, b_frame, b_size, &now) ==
        UIM_CORE_IDENTITY_ERR_REPLAY);

  CHECK(close_node(&a));
  CHECK(close_node(&b));
  CHECK(close_node(&c));
  puts("CORE identity: Ed25519 trust, signed discovery, replay window and bounded message ownership passed");
  return 0;
}
