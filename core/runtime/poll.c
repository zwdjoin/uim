#include "poll_internal.h"
#include "task_manager_internal.h"

#include <string.h>

static uim_poll_status_t map_timer_status(uim_timer_status_t status) {
  switch (status) {
  case UIM_TIMER_OK:
    return UIM_POLL_OK;
  case UIM_TIMER_QUEUE_FULL:
    return UIM_POLL_QUEUE_FULL;
  case UIM_TIMER_QUEUE_EXHAUSTED:
    return UIM_POLL_QUEUE_EXHAUSTED;
  case UIM_TIMER_CONFIG_MISMATCH:
    return UIM_POLL_CONFIG_MISMATCH;
  case UIM_TIMER_CLOCK_REGRESSION:
    return UIM_POLL_CLOCK_REGRESSION;
  case UIM_TIMER_BUDGET_EXCEEDED:
    return UIM_POLL_BUDGET_EXCEEDED;
  default:
    return UIM_POLL_INTERNAL;
  }
}

static uim_poll_status_t
poll_step_legacy(uim_core_t *owner, uim_timer_manager_t *timers,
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
  timer_status =
      uim_timer_collect_due(timers, now_ns, max_timer_events, &timers_enqueued,
                            &timer_immediate, &next_wake_valid, &next_wake_ns);
  queue_query_ok = uim_timer_manager_has_pending_events(timers, &queue_pending);
  operation_status = uim_operation_next_completion(
      operations, &completion_handle, &completion_state, &completion_sequence);
  operation_query_ok = operation_status == UIM_OPERATION_EMPTY ||
                       operation_status == UIM_OPERATION_OK;
  if (operation_status == UIM_OPERATION_OK)
    operation_pending = 1;

  result.timers_enqueued = timers_enqueued;
  if (timer_status == UIM_TIMER_OK || timer_status == UIM_TIMER_QUEUE_FULL) {
    result.immediate_work =
        timer_immediate || queue_pending || operation_pending;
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

uim_poll_status_t uim_core_poll_step(uim_core_t *owner,
                                     uim_timer_manager_t *timers,
                                     uim_operation_manager_t *operations,
                                     uint64_t now_ns, size_t max_timer_events,
                                     uim_poll_result_t *out_result) {
  return poll_step_legacy(owner, timers, operations, now_ns, max_timer_events,
                          out_result);
}

static int capture_timer_events(uim_event_queue_t *events,
    uim_provider_source_manager_t *sources, uim_task_manager_t *tasks,
    size_t expected, size_t *out_captured) {
  size_t captured = 0U;
  unsigned char payload[UIM_TIMER_EVENT_ENVELOPE_SIZE + 32U];
  for (;;) {
    uim_event_view_t view;
    size_t required = 0U, n = 0U;
    uim_event_queue_status_t qs = uim_event_queue_peek(
        events, &view, payload, sizeof(payload), &required);
    if (qs == UIM_EVENT_QUEUE_EMPTY) break;
    if (qs != UIM_EVENT_QUEUE_OK) return 0;
    if (uim_provider_source_event_is_internal(sources, &view)) {
      if (!uim_provider_source_capture_events(sources, &n) || n == 0U)
        return 0;
    } else if (uim_task_event_is_internal(tasks, &view)) {
      if (!uim_task_capture_events(tasks, &n) || n == 0U) return 0;
    } else {
      break;
    }
    if (n > SIZE_MAX - captured) return 0;
    captured += n;
    if (captured > expected) return 0;
  }
  *out_captured = captured;
  return 1;
}

uim_poll_status_t uim_core_poll_step_with_sources(
    uim_core_t *owner, uim_timer_manager_t *timers,
    uim_operation_manager_t *operations, uim_provider_source_manager_t *sources,
    uim_task_manager_t *tasks, uim_event_queue_t *events, uint64_t now_ns,
    size_t max_timer_events, uint64_t *submit_sequence, int allow_admit,
    uim_poll_result_t *out_result) {
  uim_poll_result_t result;
  uim_poll_status_t status = UIM_POLL_OK;
  uim_timer_status_t timer_status = UIM_TIMER_OK;
  uim_operation_handle_t h;
  uim_operation_state_t state;
  uint64_t seq, before_sequence;
  size_t remaining, timer_count = 0U, captured = 0U;
  int source_more = 0, timer_immediate = 0, wake_valid = 0;
  int queue_pending = 0, query_ok, operation_pending = 0;
  int source_ok;
  uint64_t wake_ns = 0U;
  if (owner == NULL || timers == NULL || operations == NULL ||
      sources == NULL || events == NULL || submit_sequence == NULL ||
      out_result == NULL ||
      max_timer_events == 0U)
    return UIM_POLL_INVALID;
  if (!uim_timer_manager_belongs_to(timers, owner) ||
      !uim_operation_manager_belongs_to(operations, owner) ||
      !uim_provider_source_belongs_to(sources, owner) ||
      (tasks != NULL && !uim_task_manager_belongs_to(tasks, owner)) ||
      !uim_event_queue_belongs_to(events, owner))
    return UIM_POLL_OWNER_MISMATCH;
  memset(&result, 0, sizeof(result));
  remaining = max_timer_events;
  source_ok = uim_provider_source_process(
      sources, submit_sequence, now_ns, &remaining, &source_more, allow_admit);
  if (!source_ok)
    return UIM_POLL_INTERNAL;
  if (source_more != 2 && remaining != 0U) {
    timer_status =
        uim_timer_collect_due(timers, now_ns, remaining, &timer_count,
                              &timer_immediate, &wake_valid, &wake_ns);
    result.timers_enqueued = timer_count;
    if (timer_count <= remaining)
      remaining -= timer_count;
    else
      remaining = 0U;
    if (!capture_timer_events(events, sources, tasks, timer_count, &captured))
      return UIM_POLL_INTERNAL;
    if (captured != timer_count)
      return UIM_POLL_INTERNAL;
    if (captured != 0U) {
      size_t due_budget = captured;
      int due_more = 0;
      before_sequence = *submit_sequence;
      source_ok =
          uim_provider_source_process(sources, submit_sequence, now_ns,
                                      &due_budget, &due_more, allow_admit);
      if (!source_ok)
        return UIM_POLL_INTERNAL;
      if (*submit_sequence != before_sequence && source_more == 0)
        source_more = due_more;
      else if (due_more == 1)
        source_more = 1;
      else if (due_more == 2 && source_more == 0)
        source_more = 2;
    }
  } else {
    timer_status =
        uim_timer_collect_due(timers, now_ns, 0U, &timer_count,
                              &timer_immediate, &wake_valid, &wake_ns);
  }
  result.timers_enqueued = timer_count;
  query_ok = uim_timer_manager_has_pending_events(timers, &queue_pending);
  {
    uim_operation_status_t os =
        uim_operation_next_completion(operations, &h, &state, &seq);
    if (os == UIM_OPERATION_OK)
      operation_pending = 1;
    else if (os != UIM_OPERATION_EMPTY)
      return UIM_POLL_INTERNAL;
  }
  result.immediate_work = queue_pending || operation_pending ||
                          (source_more != 2 && timer_immediate) ||
                          source_more == 1;
  result.work_used = max_timer_events - remaining;
  result.next_wake_valid = wake_valid;
  result.next_wake_ns = wake_valid ? wake_ns : 0U;
  if (source_more == 2 && wake_valid && wake_ns <= now_ns) {
    result.next_wake_valid = 0;
    result.next_wake_ns = 0U;
  }
  if (!query_ok)
    status = UIM_POLL_INTERNAL;
  else if (timer_status != UIM_TIMER_OK && timer_status != UIM_TIMER_QUEUE_FULL)
    status = map_timer_status(timer_status);
  else if (timer_status == UIM_TIMER_QUEUE_FULL)
    status = UIM_POLL_QUEUE_FULL;
  *out_result = result;
  return status;
}
