#ifndef UIM_CORE_TIMER_INTERNAL_H
#define UIM_CORE_TIMER_INTERNAL_H

#include "event_queue_internal.h"
#include "handle_internal.h"

#define UIM_TIMER_EVENT_ENVELOPE_SIZE 36U

typedef struct uim_timer_manager uim_timer_manager_t;
typedef uim_handle_t uim_timer_handle_t;

typedef enum uim_timer_status {
  UIM_TIMER_OK,
  UIM_TIMER_INVALID,
  UIM_TIMER_INVALID_HANDLE,
  UIM_TIMER_FULL,
  UIM_TIMER_EXHAUSTED,
  UIM_TIMER_TOO_LATE,
  UIM_TIMER_QUEUE_FULL,
  UIM_TIMER_QUEUE_EXHAUSTED,
  UIM_TIMER_CONFIG_MISMATCH,
  UIM_TIMER_CLOCK_REGRESSION,
  UIM_TIMER_OVERFLOW,
  UIM_TIMER_BUDGET_EXCEEDED,
  UIM_TIMER_NO_MEMORY,
  UIM_TIMER_BUSY,
  UIM_TIMER_INTERNAL
} uim_timer_status_t;

uim_timer_status_t uim_timer_manager_open(uim_core_t *owner,
    uim_handle_registry_t *handles, uim_event_queue_t *events,
    size_t capacity, size_t max_user_payload_bytes,
    uim_timer_manager_t **out);
int uim_timer_manager_belongs_to(const uim_timer_manager_t *, const uim_core_t *);
int uim_timer_manager_has_pending_events(const uim_timer_manager_t *, int *out_pending);
uim_timer_status_t uim_timer_manager_preflight_close(const uim_timer_manager_t *);
uim_timer_status_t uim_timer_cancel_all(uim_timer_manager_t *, size_t *);
uim_timer_status_t uim_timer_schedule(uim_timer_manager_t *manager,
    uint64_t now_ns, uint64_t first_deadline_ns, uint64_t period_ns,
    uint32_t event_type, const void *payload, size_t payload_size,
    uim_timer_handle_t *out_handle);
uim_timer_status_t uim_timer_cancel(uim_timer_manager_t *manager,
    uim_timer_handle_t handle);
uim_timer_status_t uim_timer_collect_due(uim_timer_manager_t *manager,
    uint64_t now_ns, size_t max_events, size_t *out_enqueued,
    int *out_immediate_work, int *out_next_wake_valid,
    uint64_t *out_next_wake_ns);
uim_timer_status_t uim_timer_manager_close(uim_timer_manager_t **manager);

#ifdef UIM_TIMER_TESTING
int uim_timer_test_schedule_sequence(uim_timer_manager_t *, uint64_t);
int uim_timer_test_expiration_ordinal(uim_timer_manager_t *,
    uim_timer_handle_t, uint64_t);
#endif

#endif
