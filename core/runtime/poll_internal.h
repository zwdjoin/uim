#ifndef UIM_CORE_POLL_INTERNAL_H
#define UIM_CORE_POLL_INTERNAL_H

#include "operation_internal.h"
#include "event_queue_internal.h"
#include "provider_source_internal.h"
#include "timer_internal.h"

struct uim_task_manager;

typedef struct uim_poll_result {
  size_t timers_enqueued;
  size_t work_used;
  int immediate_work;
  int next_wake_valid;
  uint64_t next_wake_ns;
} uim_poll_result_t;

typedef enum uim_poll_status {
  UIM_POLL_OK,
  UIM_POLL_INVALID,
  UIM_POLL_OWNER_MISMATCH,
  UIM_POLL_CLOCK_REGRESSION,
  UIM_POLL_QUEUE_FULL,
  UIM_POLL_QUEUE_EXHAUSTED,
  UIM_POLL_CONFIG_MISMATCH,
  UIM_POLL_BUDGET_EXCEEDED,
  UIM_POLL_INTERNAL
} uim_poll_status_t;

/* Private, bounded and nonblocking. All objects must remain alive and belong
   to owner for the duration of this externally serialized call. Preflight
   errors leave out_result unchanged; after preflight it is written once. */
uim_poll_status_t uim_core_poll_step(uim_core_t *owner,
                                     uim_timer_manager_t *timers,
                                     uim_operation_manager_t *operations,
                                     uint64_t now_ns, size_t max_timer_events,
                                     uim_poll_result_t *out_result);
uim_poll_status_t
uim_core_poll_step_with_sources(uim_core_t *, uim_timer_manager_t *,
                                uim_operation_manager_t *,
                                uim_provider_source_manager_t *,
                                struct uim_task_manager *, uim_event_queue_t *,
                                uint64_t, size_t, uint64_t *, int,
                                uim_poll_result_t *);

#endif
