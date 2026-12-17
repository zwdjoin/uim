#ifndef UIM_CORE_TASK_H
#define UIM_CORE_TASK_H

#include "uim/core_capability.h"
#include "uim/core_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CORE_TASK_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_TASK_ERR_NOT_FOUND INT32_C(60)
#define UIM_CORE_TASK_ERR_NO_ELIGIBLE_PEER INT32_C(61)
#define UIM_CORE_TASK_FLAG_DEADLINE_VALID UINT32_C(0x1)
#define UIM_CORE_TASK_STATE_QUEUED UINT32_C(1)
#define UIM_CORE_TASK_STATE_SUBMITTED UINT32_C(2)
#define UIM_CORE_TASK_STATE_RUNNING UINT32_C(3)
#define UIM_CORE_TASK_STATE_CANCEL_REQUESTED UINT32_C(4)
#define UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN UINT32_C(5)
#define UIM_CORE_TASK_STATE_SUCCEEDED UINT32_C(6)
#define UIM_CORE_TASK_STATE_FAILED UINT32_C(7)
#define UIM_CORE_TASK_STATE_CANCELLED UINT32_C(8)
#define UIM_CORE_TASK_STATE_EXPIRED UINT32_C(9)

typedef struct uim_task_id_v1 { uint64_t opaque[2]; } uim_task_id_v1_t;

typedef struct uim_task_manager_config_v1 {
  uint32_t struct_size, abi_version;
  uint64_t capacity, max_description_bytes;
  uint64_t reserved[2];
} uim_task_manager_config_v1_t;

/* The bounded description is copied on submit and reused as the request bytes
 * when an executor explicitly dispatches the task through a matching local
 * Capability. The task kind is application-defined and never treated as an
 * authorization grant. */
typedef struct uim_task_descriptor_v1 {
  uint32_t struct_size, abi_version;
  uint32_t task_kind, required_capability_kind;
  uint32_t operation_kind, flags;
  uint64_t description_size;
  const void *description;
  uim_time_point_v1_t deadline;
  uint64_t reserved[2];
} uim_task_descriptor_v1_t;

typedef struct uim_task_view_v1 {
  uint32_t struct_size, abi_version, state, task_kind;
  uint32_t required_capability_kind, operation_kind;
  uint32_t flags, reserved0;
  uim_task_id_v1_t id;
  uim_capability_id_v1_t capability_id;
  uim_operation_id_v1_t operation_id;
  uint64_t description_size, state_version;
  uint64_t reserved[2];
} uim_task_view_v1_t;

/* Snapshot of a selected remote executor. This is only a local assignment
 * record; the authenticated remote Capability protocol remains authoritative
 * for execution and response identity. */
typedef struct uim_task_assignment_v1 {
  uint32_t struct_size, abi_version, state, reserved0;
  uim_task_id_v1_t task_id;
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t session_generation;
  uint64_t remote_request_id;
  uint64_t reserved[2];
} uim_task_assignment_v1_t;

/* Configure once in READY after Provider and Capability Registries exist.
 * Submission is RUNNING-only and reserves one bounded record and its copied
 * description. A valid deadline must use this Runtime's domain and epoch,
 * zero uncertainty, and is enforced by the existing bounded Timer/Event
 * Queue. QUEUED tasks have not started work. Local dispatch selects the
 * first matching real Capability in registry order, then submits one ordinary
 * Provider Operation. state_version advances monotonically when a state
 * change is first observed. Query preserves OUTCOME_UNKNOWN; no retry is
 * implied.
 * Results remain owned by the existing ordered Completion queue until
 * task_result_consume succeeds. A task is releasable only before dispatch or
 * after its completion was consumed (UNKNOWN is never releasable). */
uint32_t uim_core_task_abi_version(void);
uim_status_t uim_core_runtime_task_manager_configure(
    uim_core_runtime_t *, const uim_task_manager_config_v1_t *);
uim_status_t uim_core_task_submit(uim_core_runtime_t *,
    const uim_task_descriptor_v1_t *, uim_task_id_v1_t *);
uim_status_t uim_core_task_query(const uim_core_runtime_t *,
    const uim_task_id_v1_t *, uim_task_view_v1_t *);
uim_status_t uim_core_task_description_read(const uim_core_runtime_t *,
    const uim_task_id_v1_t *, void *, uint64_t, uint64_t *);
uim_status_t uim_core_task_dispatch_local(uim_core_runtime_t *,
    const uim_task_id_v1_t *);
/* Deterministically selects an eligible peer from fresh authenticated
 * Capability and same-session resource caches, then starts one existing
 * read-only/idempotent remote operation. Tasks with non-empty descriptions
 * are not remotely dispatched by this first implementation. No retry occurs. */
uim_status_t uim_core_task_assign_remote(uim_core_runtime_t *,
    const uim_task_id_v1_t *, const uim_time_point_v1_t *,
    uim_task_assignment_v1_t *);
uim_status_t uim_core_task_assignment_query(const uim_core_runtime_t *,
    const uim_task_id_v1_t *, uim_task_assignment_v1_t *);
uim_status_t uim_core_task_cancel(uim_core_runtime_t *,
    const uim_task_id_v1_t *);
uim_status_t uim_core_task_result_consume(uim_core_runtime_t *,
    const uim_task_id_v1_t *, void *, uint64_t, uint64_t *);
uim_status_t uim_core_task_release(uim_core_runtime_t *,
    const uim_task_id_v1_t *);

#ifdef __cplusplus
}
#endif
#endif
