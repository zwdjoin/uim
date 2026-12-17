#ifndef UIM_CORE_TASK_MANAGER_INTERNAL_H
#define UIM_CORE_TASK_MANAGER_INTERNAL_H

#include "capability_registry_internal.h"
#include "event_queue_internal.h"
#include "handle_internal.h"
#include "operation_internal.h"
#include "uim/core_remote_capability.h"
#include "timer_internal.h"
#include "uim/core_task.h"

typedef struct uim_task_manager uim_task_manager_t;

uim_status_t uim_task_manager_open(uim_core_t *, uim_handle_registry_t *,
    uim_capability_registry_t *, uim_operation_manager_t *, uim_timer_manager_t *,
    uim_event_queue_t *, size_t, size_t, size_t, uint64_t, uint64_t,
    uim_task_manager_t **);
int uim_task_manager_belongs_to(const uim_task_manager_t *, const uim_core_t *);
uim_status_t uim_task_manager_preflight_close(const uim_task_manager_t *);
uim_status_t uim_task_manager_close(uim_task_manager_t **);
uim_status_t uim_task_submit(uim_task_manager_t *, uim_core_runtime_t *,
    const uim_task_descriptor_v1_t *, uim_task_id_v1_t *);
uim_status_t uim_task_query(uim_task_manager_t *, const uim_task_id_v1_t *,
    uim_task_view_v1_t *);
uim_status_t uim_task_description_read(const uim_task_manager_t *,
    const uim_task_id_v1_t *, void *, size_t, size_t *);
uim_status_t uim_task_dispatch_local(uim_task_manager_t *, uim_core_runtime_t *,
    const uim_task_id_v1_t *);
uim_status_t uim_task_assign_remote(uim_task_manager_t *, uim_core_runtime_t *,
    const uim_task_id_v1_t *, const uim_time_point_v1_t *,
    uim_task_assignment_v1_t *);
uim_status_t uim_task_assignment_query(const uim_task_manager_t *,
    const uim_task_id_v1_t *, uim_task_assignment_v1_t *);
uim_status_t uim_task_remote_result_consume(uim_task_manager_t *,
    const uim_task_id_v1_t *, void *, size_t, size_t *);
int uim_task_remote_response_consumed(uim_task_manager_t *,
    const uim_core_remote_capability_response_v1_t *);
void uim_task_timers_cancelled(uim_task_manager_t *);
uim_status_t uim_task_cancel(uim_task_manager_t *, uim_core_runtime_t *,
    const uim_task_id_v1_t *);
uim_status_t uim_task_result_operation(const uim_task_manager_t *,
    const uim_task_id_v1_t *, uim_operation_id_v1_t *);
uim_status_t uim_task_release(uim_task_manager_t *, const uim_task_id_v1_t *);
void uim_task_completion_consumed(uim_task_manager_t *,
    const uim_operation_id_v1_t *, uint32_t terminal_state);
int uim_task_event_is_internal(const uim_task_manager_t *,
    const uim_event_view_t *);
int uim_task_capture_events(uim_task_manager_t *, size_t *out_count);

#endif
