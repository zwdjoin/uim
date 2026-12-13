#include "device_internal.h"
#include "event_queue_internal.h"
#include "memory_internal.h"
#include "operation_internal.h"
#include "poll_internal.h"
#include "timer_internal.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);    \
      return 0;                                                                \
    }                                                                          \
  } while (0)

typedef struct fixture {
  uim_core_t *core;
  uim_handle_registry_t *handles;
  uim_event_queue_t *events;
  uim_timer_manager_t *timers;
  uim_operation_manager_t *operations;
} fixture_t;

static void *allocate(void *context, size_t size, size_t alignment) {
  (void)context;
  if (alignment > _Alignof(max_align_t)) return NULL;
  return malloc(size);
}

static void deallocate(void *context, void *address, size_t size,
                       size_t alignment) {
  (void)context;
  (void)size;
  (void)alignment;
  free(address);
}

static int open_fixture(fixture_t *f, size_t queue_capacity,
                       size_t queue_payload, size_t timer_capacity) {
  uim_core_config_v1_t config = {0};
  uim_allocator_v1_t allocator = {0};
  memset(f, 0, sizeof(*f));
  config.struct_size = (uint32_t)sizeof(config);
  config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.allocate = allocate;
  allocator.deallocate = deallocate;
  allocator.instance_budget_bytes = UINT64_C(4) * 1024U * 1024U;
  if (uim_core_create(&config, &allocator, &f->core) != UIM_OK) return 0;
  if (uim_handle_registry_open(f->core, 32U, &f->handles) != UIM_HANDLE_OK)
    return 0;
  if (uim_event_queue_open(f->core, queue_capacity, queue_payload,
                           &f->events) != UIM_EVENT_QUEUE_OK) return 0;
  if (uim_timer_manager_open(f->core, f->handles, f->events,
                             timer_capacity, 8U, &f->timers) != UIM_TIMER_OK)
    return 0;
  if (uim_operation_manager_open(f->core, f->handles, 8U, 8U, 8U, 8U,
                                 &f->operations) != UIM_OPERATION_OK)
    return 0;
  return 1;
}

static int close_fixture(fixture_t *f) {
  if (f->timers != NULL &&
      uim_timer_manager_close(&f->timers) != UIM_TIMER_OK) return 0;
  if (f->operations != NULL &&
      uim_operation_manager_close(&f->operations) != UIM_OPERATION_OK)
    return 0;
  if (f->events != NULL &&
      uim_event_queue_close(&f->events) != UIM_EVENT_QUEUE_OK) return 0;
  if (f->handles != NULL &&
      uim_handle_registry_close(&f->handles) != UIM_HANDLE_OK) return 0;
  return uim_core_destroy(&f->core) == UIM_OK;
}

static int pop_type(fixture_t *f, uint32_t expected_type) {
  uim_event_view_t view;
  size_t required = 0U;
  unsigned char payload[128];
  uim_event_queue_status_t status = uim_event_queue_pop(
      f->events, &view, payload, sizeof(payload), &required);
  return status == UIM_EVENT_QUEUE_OK && view.type == expected_type &&
         required == view.payload_size;
}

static int poll_preserves_invalid_output(void) {
  fixture_t f;
  uim_poll_result_t result, expected;
  CHECK(open_fixture(&f, 8U, 64U, 8U));
  memset(&result, 0xA5, sizeof(result));
  expected = result;
  CHECK(uim_core_poll_step(NULL, f.timers, f.operations, 0U, 1U, &result)
        == UIM_POLL_INVALID);
  CHECK(memcmp(&result, &expected, sizeof(result)) == 0);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 0U, 0U, &result)
        == UIM_POLL_INVALID);
  CHECK(memcmp(&result, &expected, sizeof(result)) == 0);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 0U, 1U, NULL)
        == UIM_POLL_INVALID);
  CHECK(close_fixture(&f));
  return 1;
}

static int readiness_and_wake_deadlines(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t timer;
  uim_operation_handle_t operation;
  uim_operation_state_t state;
  CHECK(open_fixture(&f, 8U, 64U, 8U));
  CHECK(uim_timer_schedule(f.timers, 0U, 5U, 0U, 10U, NULL, 0U, &timer)
        == UIM_TIMER_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 4U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.timers_enqueued == 0U && result.immediate_work == 0 &&
        result.next_wake_valid == 1 && result.next_wake_ns == 5U);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 5U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.timers_enqueued == 1U && result.immediate_work == 1 &&
        result.next_wake_valid == 0 && result.next_wake_ns == 0U);
  CHECK(pop_type(&f, 10U));

  CHECK(uim_operation_submit(f.operations, 2U, NULL, 0U, &operation)
        == UIM_OPERATION_OK);
  CHECK(uim_operation_mark_running(f.operations, operation) == UIM_OPERATION_OK);
  CHECK(uim_operation_complete(f.operations, operation,
      UIM_OPERATION_RESULT_SUCCESS, 0U, NULL, 0U) == UIM_OPERATION_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 5U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.immediate_work == 1 && result.next_wake_valid == 0);
  CHECK(uim_operation_status(f.operations, operation, &state) == UIM_OPERATION_OK &&
        state == UIM_OPERATION_COMPLETED);
  CHECK(uim_operation_ack_completion(f.operations, operation) == UIM_OPERATION_OK);
  CHECK(uim_operation_release(f.operations, operation) == UIM_OPERATION_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 5U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.immediate_work == 0 && result.next_wake_valid == 0);
  CHECK(close_fixture(&f));
  return 1;
}

static int ordinary_queue_readiness(void) {
  fixture_t f;
  uim_poll_result_t result;
  CHECK(open_fixture(&f, 4U, 64U, 4U));
  CHECK(uim_event_queue_push(f.events, 77U, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 0U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.immediate_work == 1 && result.timers_enqueued == 0U);
  CHECK(pop_type(&f, 77U));
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 0U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.immediate_work == 0);
  CHECK(close_fixture(&f));
  return 1;
}

static int bounded_due_order(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t handles[3];
  size_t i;
  CHECK(open_fixture(&f, 8U, 64U, 4U));
  for (i = 0U; i < 3U; ++i)
    CHECK(uim_timer_schedule(f.timers, 0U, 5U, 0U, (uint32_t)(20U + i),
        NULL, 0U, &handles[i]) == UIM_TIMER_OK);
  for (i = 0U; i < 3U; ++i) {
    CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 5U, 1U, &result)
          == UIM_POLL_OK);
    CHECK(result.timers_enqueued == 1U && result.immediate_work == 1);
    CHECK(pop_type(&f, (uint32_t)(20U + i)));
    if (i < 2U)
      CHECK(result.next_wake_valid == 1 && result.next_wake_ns == 5U);
    else
      CHECK(result.next_wake_valid == 0 && result.next_wake_ns == 0U);
  }
  CHECK(close_fixture(&f));
  return 1;
}

static int queue_full_partial_retry(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t first, second;
  CHECK(open_fixture(&f, 2U, 64U, 4U));
  CHECK(uim_event_queue_push(f.events, 99U, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_timer_schedule(f.timers, 0U, 1U, 0U, 30U, NULL, 0U, &first)
        == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 0U, 1U, 0U, 31U, NULL, 0U, &second)
        == UIM_TIMER_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 1U, 2U, &result)
        == UIM_POLL_QUEUE_FULL);
  CHECK(result.timers_enqueued == 1U && result.immediate_work == 1 &&
        result.next_wake_valid == 1 && result.next_wake_ns == 1U);
  CHECK(pop_type(&f, 99U));
  CHECK(pop_type(&f, 30U));
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 1U, 2U, &result)
        == UIM_POLL_OK);
  CHECK(result.timers_enqueued == 1U && result.immediate_work == 1);
  CHECK(pop_type(&f, 31U));
  CHECK(close_fixture(&f));
  return 1;
}

static int clock_regression_does_not_advance(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t timer;
  CHECK(open_fixture(&f, 4U, 64U, 4U));
  CHECK(uim_timer_schedule(f.timers, 10U, 20U, 0U, 40U, NULL, 0U, &timer)
        == UIM_TIMER_OK);
  CHECK(uim_event_queue_push(f.events, 41U, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 9U, 1U, &result)
        == UIM_POLL_CLOCK_REGRESSION);
  CHECK(result.timers_enqueued == 0U && result.immediate_work == 1 &&
        result.next_wake_valid == 0 && result.next_wake_ns == 0U);
  CHECK(pop_type(&f, 41U));
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 10U, 1U, &result)
        == UIM_POLL_OK);
  CHECK(result.immediate_work == 0 && result.next_wake_valid == 1 &&
        result.next_wake_ns == 20U);
  CHECK(uim_timer_cancel(f.timers, timer) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));
  return 1;
}

static int uint64_deadline_boundaries(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t near_max, periodic;
  CHECK(open_fixture(&f, 4U, 64U, 4U));
  CHECK(uim_timer_schedule(f.timers, 0U, UINT64_MAX - 1U, 0U, 50U,
      NULL, 0U, &near_max) == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 0U, UINT64_MAX - 2U, 10U, 51U,
      NULL, 0U, &periodic) == UIM_TIMER_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations,
      UINT64_MAX - 3U, 1U, &result) == UIM_POLL_OK);
  CHECK(result.timers_enqueued == 0U && result.next_wake_valid == 1 &&
        result.next_wake_ns == UINT64_MAX - 2U);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations,
      UINT64_MAX - 2U, 1U, &result) == UIM_POLL_OK);
  CHECK(result.timers_enqueued == 1U && result.immediate_work == 1 &&
        result.next_wake_valid == 1 && result.next_wake_ns == UINT64_MAX - 1U);
  CHECK(pop_type(&f, 51U));
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations,
      UINT64_MAX - 1U, 1U, &result) == UIM_POLL_OK);
  CHECK(result.timers_enqueued == 1U && result.next_wake_valid == 0 &&
        result.next_wake_ns == 0U);
  CHECK(pop_type(&f, 50U));
  CHECK(close_fixture(&f));
  return 1;
}

static int queue_exhaustion_is_reported_once(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t first, second;
  CHECK(open_fixture(&f, 4U, 64U, 4U));
  CHECK(uim_timer_schedule(f.timers, 0U, 1U, 0U, 60U, NULL, 0U, &first)
        == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 0U, 1U, 0U, 61U, NULL, 0U, &second)
        == UIM_TIMER_OK);
  CHECK(uim_event_queue_test_sequence(f.events, UINT64_MAX));
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 1U, 2U, &result)
        == UIM_POLL_QUEUE_EXHAUSTED);
  CHECK(result.timers_enqueued == 1U && result.immediate_work == 1 &&
        result.next_wake_valid == 0 && result.next_wake_ns == 0U);
  CHECK(pop_type(&f, 60U));
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 1U, 2U, &result)
        == UIM_POLL_QUEUE_EXHAUSTED);
  CHECK(result.timers_enqueued == 0U && result.immediate_work == 0 &&
        result.next_wake_valid == 0 && result.next_wake_ns == 0U);
  CHECK(uim_timer_cancel(f.timers, second) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));
  return 1;
}

static int config_mismatch_poison(void) {
  fixture_t f;
  uim_poll_result_t result;
  uim_timer_handle_t timer;
  CHECK(open_fixture(&f, 2U, 35U, 2U));
  CHECK(uim_timer_schedule(f.timers, 0U, 0U, 0U, 70U, NULL, 0U, &timer)
        == UIM_TIMER_OK);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 0U, 1U, &result)
        == UIM_POLL_CONFIG_MISMATCH);
  CHECK(result.timers_enqueued == 0U && result.immediate_work == 0 &&
        result.next_wake_valid == 0 && result.next_wake_ns == 0U);
  CHECK(uim_core_poll_step(f.core, f.timers, f.operations, 0U, 1U, &result)
        == UIM_POLL_CONFIG_MISMATCH);
  CHECK(result.timers_enqueued == 0U && result.next_wake_valid == 0);
  CHECK(uim_timer_cancel(f.timers, timer) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));
  return 1;
}

static int owner_mismatch_is_preflighted(void) {
  fixture_t a, b;
  uim_timer_manager_t *foreign_handles_timer = NULL;
  uim_timer_manager_t *foreign_queue_timer = NULL;
  uim_operation_manager_t *foreign_handles_operations = NULL;
  uim_poll_result_t result, expected;
  CHECK(open_fixture(&a, 4U, 64U, 4U));
  CHECK(open_fixture(&b, 4U, 64U, 4U));
  CHECK(uim_timer_manager_open(a.core, b.handles, a.events, 2U, 8U,
                               &foreign_handles_timer) == UIM_TIMER_OK);
  CHECK(uim_timer_manager_open(a.core, a.handles, b.events, 2U, 8U,
                               &foreign_queue_timer) == UIM_TIMER_OK);
  CHECK(uim_operation_manager_open(a.core, b.handles, 2U, 2U, 8U, 8U,
      &foreign_handles_operations) == UIM_OPERATION_OK);

  memset(&result, 0x5A, sizeof(result));
  expected = result;
  CHECK(uim_core_poll_step(a.core, b.timers, a.operations, 0U, 1U, &result)
        == UIM_POLL_OWNER_MISMATCH);
  CHECK(memcmp(&result, &expected, sizeof(result)) == 0);
  CHECK(uim_core_poll_step(a.core, foreign_handles_timer, a.operations,
      0U, 1U, &result) == UIM_POLL_OWNER_MISMATCH);
  CHECK(memcmp(&result, &expected, sizeof(result)) == 0);
  CHECK(uim_core_poll_step(a.core, foreign_queue_timer, a.operations,
      0U, 1U, &result) == UIM_POLL_OWNER_MISMATCH);
  CHECK(memcmp(&result, &expected, sizeof(result)) == 0);
  CHECK(uim_core_poll_step(a.core, a.timers, foreign_handles_operations,
      0U, 1U, &result) == UIM_POLL_OWNER_MISMATCH);
  CHECK(memcmp(&result, &expected, sizeof(result)) == 0);

  CHECK(uim_timer_manager_close(&foreign_handles_timer) == UIM_TIMER_OK);
  CHECK(uim_timer_manager_close(&foreign_queue_timer) == UIM_TIMER_OK);
  CHECK(uim_operation_manager_close(&foreign_handles_operations)
        == UIM_OPERATION_OK);
  CHECK(close_fixture(&a));
  CHECK(close_fixture(&b));
  return 1;
}

int main(void) {
  if (!poll_preserves_invalid_output() || !readiness_and_wake_deadlines() ||
      !ordinary_queue_readiness() || !bounded_due_order() ||
      !queue_full_partial_retry() || !clock_regression_does_not_advance() ||
      !uint64_deadline_boundaries() || !queue_exhaustion_is_reported_once() ||
      !config_mismatch_poison() || !owner_mismatch_is_preflighted()) {
    return 1;
  }
  return 0;
}
