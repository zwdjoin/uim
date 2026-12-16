#include "uim/core_messaging.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x);              \
      return 1;                                                                \
    }                                                                          \
  } while (0)

typedef struct allocation_state {
  size_t live;
} allocation_state_t;

static void *allocate(void *context, size_t size, size_t alignment) {
  allocation_state_t *state = (allocation_state_t *)context;
  (void)alignment;
  void *memory = malloc(size);
  if (memory != NULL)
    ++state->live;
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

static int open_runtime(uim_core_t **core, uim_core_runtime_t **runtime,
                        allocation_state_t *allocation, uint64_t budget) {
  uim_core_config_v1_t core_config = {0};
  uim_allocator_v1_t allocator = {0};
  uim_core_runtime_config_v1_t runtime_config = {0};
  core_config.struct_size = sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = allocation;
  allocator.allocate = allocate;
  allocator.deallocate = deallocate;
  allocator.instance_budget_bytes = budget;
  if (uim_core_create(&core_config, &allocator, core) != UIM_OK ||
      uim_core_init(*core) != UIM_OK)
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
  runtime_config.time_domain_id = 1U;
  runtime_config.epoch_id = 1U;
  return uim_core_runtime_open(*core, &runtime_config, runtime) == UIM_OK;
}

static void init_messaging_config(uim_core_messaging_config_v1_t *config,
                                  uint64_t address, uint64_t session,
                                  uint64_t out_capacity,
                                  uint64_t in_capacity) {
  memset(config, 0, sizeof(*config));
  config->struct_size = sizeof(*config);
  config->abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  config->local_address = address;
  config->session_generation = session;
  config->outbound_capacity = out_capacity;
  config->inbound_capacity = in_capacity;
  config->max_payload_bytes = 16U;
}

static void init_message_view(uim_core_message_view_v1_t *view) {
  memset(view, 0, sizeof(*view));
  view->struct_size = sizeof(*view);
  view->abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
}

static int stop_and_close(uim_core_t **core, uim_core_runtime_t **runtime) {
  if (uim_core_runtime_quiesce(*runtime) != UIM_OK ||
      uim_core_request_stop(*core) != UIM_OK ||
      uim_core_runtime_close(runtime) != UIM_OK ||
      uim_core_destroy(core) != UIM_OK)
    return 0;
  return 1;
}

int main(void) {
  uim_core_t *sender = NULL, *receiver = NULL;
  uim_core_runtime_t *sender_runtime = NULL, *receiver_runtime = NULL;
  allocation_state_t sender_allocation = {0U}, receiver_allocation = {0U};
  uim_core_messaging_config_v1_t sender_config, receiver_config, bad_config;
  uim_core_message_id_v1_t id, wrong_id;
  uim_core_message_view_v1_t view, snapshot;
  unsigned char frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char invalid_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char received[8] = {0};
  uint64_t required = 0U, frame_size = 0U;

  CHECK(uim_core_messaging_abi_version() ==
        UIM_CORE_MESSAGING_ABI_VERSION_1);
  CHECK(open_runtime(&sender, &sender_runtime, &sender_allocation,
                     UINT64_C(1) << 20));
  CHECK(open_runtime(&receiver, &receiver_runtime, &receiver_allocation,
                     UINT64_C(1) << 20));
  init_messaging_config(&sender_config, 11U, 9U, 2U, 2U);
  init_messaging_config(&receiver_config, 22U, 12U, 2U, 1U);
  bad_config = sender_config;
  bad_config.abi_version++;
  CHECK(uim_core_runtime_messaging_configure(sender_runtime, &bad_config) ==
        UIM_ERR_ABI_MISMATCH);
  bad_config = sender_config;
  bad_config.max_payload_bytes = UIM_CORE_MESSAGE_MAX_PAYLOAD_V1 + 1U;
  CHECK(uim_core_runtime_messaging_configure(sender_runtime, &bad_config) ==
        UIM_ERR_INVALID_ARGUMENT);
  bad_config = sender_config;
  bad_config.local_address = UIM_CORE_MESSAGE_BROADCAST_ADDRESS;
  CHECK(uim_core_runtime_messaging_configure(sender_runtime, &bad_config) ==
        UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_runtime_messaging_configure(sender_runtime, &sender_config) ==
        UIM_OK);
  CHECK(uim_core_runtime_messaging_configure(receiver_runtime,
                                             &receiver_config) == UIM_OK);
  CHECK(uim_core_runtime_messaging_configure(sender_runtime, &sender_config) ==
        UIM_ERR_INVALID_STATE);
  CHECK(uim_core_start(sender) == UIM_OK);
  CHECK(uim_core_start(receiver) == UIM_OK);
  CHECK(uim_core_runtime_message_send(
            sender_runtime, UIM_CORE_MESSAGE_BROADCAST_ADDRESS, 7U, "x", 1U,
            &id) == UIM_ERR_INVALID_ARGUMENT);

  memset(&id, 0, sizeof(id));
  CHECK(uim_core_runtime_message_send(sender_runtime, 22U, 7U, "hello", 5U,
                                      &id) == UIM_OK);
  CHECK(id.source_address == 11U && id.session_generation == 9U &&
        id.sequence == 1U && id.reserved == 0U);
  init_message_view(&view);
  snapshot = view;
  required = 0U;
  CHECK(uim_core_runtime_message_outbound_peek(sender_runtime, &view, frame,
      UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 1U, &required) ==
      UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL);
  CHECK(required == UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 5U);
  frame_size = required;
  CHECK(memcmp(&view, &snapshot, sizeof(view)) == 0);

  init_message_view(&view);
  CHECK(uim_core_runtime_message_outbound_peek(sender_runtime, &view, frame,
      sizeof(frame), &required) == UIM_OK);
  CHECK(required == UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 + 5U);
  CHECK(view.message_type == 7U && view.source_address == 11U &&
        view.destination_address == 22U && view.session_generation == 9U &&
        view.sequence == 1U && view.payload_size == 5U);
  CHECK(memcmp(frame, "UIM1", 4U) == 0 && frame[4] == 0U && frame[5] == 1U &&
        frame[6] == 0U && frame[7] == UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 &&
        memcmp(frame + UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1, "hello", 5U) == 0);
  wrong_id = id;
  wrong_id.sequence++;
  CHECK(uim_core_runtime_message_outbound_consume(sender_runtime, &wrong_id) ==
        UIM_ERR_INVALID_STATE);
  memcpy(invalid_frame, frame, (size_t)required);
  invalid_frame[5] = 2U;
  CHECK(uim_core_runtime_message_deliver(receiver_runtime, invalid_frame,
      frame_size) == UIM_ERR_ABI_MISMATCH);
  memcpy(invalid_frame, frame, (size_t)required);
  invalid_frame[52] = 1U;
  CHECK(uim_core_runtime_message_deliver(receiver_runtime, invalid_frame,
      frame_size) == UIM_ERR_INVALID_ARGUMENT);
  memcpy(invalid_frame, frame, (size_t)required);
  invalid_frame[31] = 23U;
  CHECK(uim_core_runtime_message_deliver(receiver_runtime, invalid_frame,
      frame_size) == UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH);
  CHECK(uim_core_runtime_message_deliver(receiver_runtime, frame, frame_size) ==
        UIM_OK);
  CHECK(uim_core_runtime_message_deliver(receiver_runtime, frame, required) ==
        UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
  CHECK(uim_core_runtime_message_outbound_consume(sender_runtime, &id) == UIM_OK);
  CHECK(uim_core_runtime_message_outbound_consume(sender_runtime, &id) ==
        UIM_CORE_RUNTIME_ERR_EMPTY);

  init_message_view(&view);
  snapshot = view;
  required = 0U;
  CHECK(uim_core_runtime_message_receive(receiver_runtime, &view, received, 2U,
      &required) == UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL);
  CHECK(required == 5U && memcmp(&view, &snapshot, sizeof(view)) == 0 &&
        received[0] == 0U);
  init_message_view(&view);
  CHECK(uim_core_runtime_message_receive(receiver_runtime, &view, received,
      sizeof(received), &required) == UIM_OK);
  CHECK(required == 5U && memcmp(received, "hello", 5U) == 0 &&
        view.source_address == 11U && view.destination_address == 22U);
  CHECK(uim_core_runtime_message_receive(receiver_runtime, &view, received,
      sizeof(received), &required) == UIM_CORE_RUNTIME_ERR_EMPTY);

  /* The transport may duplicate frames. Messaging v1 exposes both arrivals;
   * authentication and bounded replay suppression belong to the next slice. */
  CHECK(uim_core_runtime_message_deliver(receiver_runtime, frame, frame_size) ==
        UIM_OK);
  init_message_view(&view);
  CHECK(uim_core_runtime_message_receive(receiver_runtime, &view, received,
      sizeof(received), &required) == UIM_OK);
  CHECK(view.sequence == id.sequence && memcmp(received, "hello", 5U) == 0);

  CHECK(uim_core_runtime_message_deliver(receiver_runtime, frame, frame_size) ==
        UIM_OK);
  CHECK(uim_core_runtime_quiesce(receiver_runtime) == UIM_OK);
  CHECK(uim_core_request_stop(receiver) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_message_receive(receiver_runtime, &view, received,
      sizeof(received), &required) == UIM_OK);
  CHECK(uim_core_request_stop(receiver) == UIM_OK);
  memset(&wrong_id, 0, sizeof(wrong_id));
  CHECK(uim_core_runtime_message_send(receiver_runtime, 11U, 7U, "x", 1U,
      &wrong_id) == UIM_ERR_INVALID_STATE);
  CHECK(uim_core_runtime_close(&receiver_runtime) == UIM_OK);
  CHECK(uim_core_destroy(&receiver) == UIM_OK);

  CHECK(stop_and_close(&sender, &sender_runtime));
  CHECK(sender_allocation.live == 0U && receiver_allocation.live == 0U);
  puts("PASS bounded Core message ABI, frame validation, ownership and drain");
  return 0;
}
