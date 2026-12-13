#include "poll_internal.h"

#include <string.h>

static uim_poll_status_t map_timer_status(uim_timer_status_t status) {
  switch (status) {
    case UIM_TIMER_OK: return UIM_POLL_OK;
    case UIM_TIMER_QUEUE_FULL: return UIM_POLL_QUEUE_FULL;
    case UIM_TIMER_QUEUE_EXHAUSTED: return UIM_POLL_QUEUE_EXHAUSTED;
    case UIM_TIMER_CONFIG_MISMATCH: return UIM_POLL_CONFIG_MISMATCH;
    case UIM_TIMER_CLOCK_REGRESSION: return UIM_POLL_CLOCK_REGRESSION;
    case UIM_TIMER_BUDGET_EXCEEDED: return UIM_POLL_BUDGET_EXCEEDED;
    default: return UIM_POLL_INTERNAL;
  }
}

uim_poll_status_t uim_core_poll_step(
    uim_core_t *owner, uim_timer_manager_t *timers,
    uim_operation_manager_t *operations, uint64_t now_ns,
    size_t max_timer_events, uim_poll_result_t *out_result) {
  uim_poll_result_t result;
  uim_timer_status_t timer_status;
  uim_poll_status_t poll_status;
  uim_operation_handle_t completion_handle;
  uim_operation_state_t completion_state;
  uint64_t completion_sequence;
  uim_operation_status_t operation_status;
  size_t timers_enqueued = 0U;
  int timer_immediate = 0;
  int next_wake_valid = 0;
  uint64_t next_wake_ns = 0U;
  int queue_pending = 0;
  int queue_query_ok;
  int operation_pending = 0;
  int operation_query_ok;

  if (owner == NULL || timers == NULL || operations == NULL ||
      out_result == NULL || max_timer_events == 0U) {
    return UIM_POLL_INVALID;
  }
  if (!uim_timer_manager_belongs_to(timers, owner) ||
      !uim_operation_manager_belongs_to(operations, owner)) {
    return UIM_POLL_OWNER_MISMATCH;
  }

  memset(&result, 0, sizeof(result));
  timer_status = uim_timer_collect_due(timers, now_ns, max_timer_events,
      &timers_enqueued, &timer_immediate, &next_wake_valid, &next_wake_ns);
  queue_query_ok = uim_timer_manager_has_pending_events(timers, &queue_pending);
  operation_status = uim_operation_next_completion(operations,
      &completion_handle, &completion_state, &completion_sequence);
  operation_query_ok = operation_status == UIM_OPERATION_EMPTY ||
                       operation_status == UIM_OPERATION_OK;
  if (operation_status == UIM_OPERATION_OK) operation_pending = 1;

  result.timers_enqueued = timers_enqueued;
  if (timer_status == UIM_TIMER_OK || timer_status == UIM_TIMER_QUEUE_FULL) {
    result.immediate_work = timer_immediate || queue_pending || operation_pending;
    result.next_wake_valid = next_wake_valid;
    result.next_wake_ns = next_wake_valid ? next_wake_ns : 0U;
  } else {
    /* Other Timer failures have no usable wake deadline; only work already
       observable by consumers can justify an immediate retry. */
    result.immediate_work = queue_pending || operation_pending;
  }

  poll_status = map_timer_status(timer_status);
  if (timer_status == UIM_TIMER_OK &&
      (!queue_query_ok || !operation_query_ok)) {
    poll_status = UIM_POLL_INTERNAL;
  }
  *out_result = result;
  return poll_status;
}
