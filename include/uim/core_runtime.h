#ifndef UIM_CORE_RUNTIME_H
#define UIM_CORE_RUNTIME_H

#include "uim/core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct uim_core_runtime uim_core_runtime_t;

#define UIM_CORE_RUNTIME_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH INT32_C(9)
#define UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION INT32_C(10)
#define UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL INT32_C(11)
#define UIM_CORE_RUNTIME_ERR_EMPTY INT32_C(12)
#define UIM_CORE_RUNTIME_ERR_EXHAUSTED INT32_C(13)
#define UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH INT32_C(14)
#define UIM_CORE_RUNTIME_ERR_QUEUE_FULL INT32_C(15)
#define UIM_CORE_RUNTIME_ERR_CONFIG_MISMATCH INT32_C(16)

#define UIM_CORE_POLL_IMMEDIATE_WORK UINT32_C(0x1)
#define UIM_CORE_POLL_NEXT_WAKE_VALID UINT32_C(0x2)
#define UIM_PROVIDER_OUTCOME_SUCCESS UINT32_C(1)
#define UIM_PROVIDER_OUTCOME_FAILURE UINT32_C(2)
#define UIM_PROVIDER_OUTCOME_CANCELLED UINT32_C(3)
#define UIM_PROVIDER_COMMAND_REQUEST UINT32_C(1)
#define UIM_PROVIDER_COMMAND_CANCEL UINT32_C(2)
#define UIM_OPERATION_STATE_ACCEPTED UINT32_C(1)
#define UIM_OPERATION_STATE_RUNNING UINT32_C(2)
#define UIM_OPERATION_STATE_CANCEL_REQUESTED UINT32_C(3)
#define UIM_OPERATION_STATE_OUTCOME_UNKNOWN UINT32_C(4)
#define UIM_OPERATION_STATE_SUCCEEDED UINT32_C(5)
#define UIM_OPERATION_STATE_FAILED UINT32_C(6)
#define UIM_OPERATION_STATE_CANCELLED UINT32_C(7)
#define UIM_OPERATION_UNKNOWN_REASON_HOST UINT32_C(1)
#define UIM_PERIODIC_SOURCE_STATE_ARMED UINT32_C(1)
#define UIM_PERIODIC_SOURCE_STATE_STOPPING UINT32_C(2)
#define UIM_PERIODIC_SOURCE_STATE_STOPPED UINT32_C(3)
#define UIM_PERIODIC_SOURCE_STATE_FAILED UINT32_C(4)
#define UIM_PERIODIC_SOURCE_STATE_EXHAUSTED UINT32_C(5)
#define UIM_PERIODIC_SOURCE_REASON_NONE UINT32_C(0)
#define UIM_PERIODIC_SOURCE_REASON_PROVIDER_FAILURE UINT32_C(1)
#define UIM_PERIODIC_SOURCE_REASON_TIME_OVERFLOW UINT32_C(2)
#define UIM_PERIODIC_SOURCE_REASON_SEQUENCE_EXHAUSTED UINT32_C(3)
#define UIM_PERIODIC_SOURCE_REASON_HANDLE_EXHAUSTED UINT32_C(4)
#define UIM_PERIODIC_SOURCE_REASON_INTERNAL_INVARIANT UINT32_C(5)

typedef struct uim_core_runtime_config_v1 {
  uint32_t struct_size, abi_version;
  uint64_t flags;
  uint64_t event_capacity, max_event_payload_bytes, timer_capacity;
  uint64_t operation_capacity, completion_capacity, max_request_bytes;
  uint64_t max_result_bytes, time_domain_id, epoch_id;
  uint64_t reserved[4];
} uim_core_runtime_config_v1_t;

typedef struct uim_time_point_v1 {
  uint32_t struct_size, abi_version;
  uint64_t time_domain_id, epoch_id, nanoseconds, uncertainty_ns;
  uint64_t reserved[2];
} uim_time_point_v1_t;

typedef struct uim_core_poll_result_v1 {
  uint32_t struct_size, abi_version, flags;
  int32_t status;
  uint64_t timers_enqueued;
  uim_time_point_v1_t next_wake;
  uint64_t reserved[2];
} uim_core_poll_result_v1_t;

typedef struct uim_event_view_v1 {
  uint32_t struct_size, abi_version, type, flags;
  uint64_t sequence, payload_size;
  uint64_t reserved[2];
} uim_event_view_v1_t;

typedef struct uim_operation_id_v1 {
  uint64_t opaque[2];
} uim_operation_id_v1_t;

typedef struct uim_completion_view_v1 {
  uint32_t struct_size, abi_version, terminal_state, result_code;
  uim_operation_id_v1_t id;
  uint64_t completion_sequence, result_size;
  uint64_t reserved[2];
} uim_completion_view_v1_t;

typedef struct uim_operation_view_v1 {
  uint32_t struct_size, abi_version, state, reserved0;
  uint64_t provider_id, sequence, request_size, result_size;
  uint64_t reserved[2];
} uim_operation_view_v1_t;

typedef struct uim_provider_request_v1 {
  uint32_t struct_size, abi_version, command, operation_kind;
  uint64_t provider_id, sequence, request_size;
  uim_operation_id_v1_t operation_id;
  uint64_t reserved[2];
} uim_provider_request_v1_t;

typedef struct uim_provider_cancel_v1 {
  uint32_t struct_size, abi_version, command, operation_kind;
  uint64_t provider_id, sequence, request_size;
  uim_operation_id_v1_t operation_id;
  uint64_t reserved[2];
} uim_provider_cancel_v1_t;

typedef struct uim_periodic_source_id_v1 {
  uint64_t opaque[2];
} uim_periodic_source_id_v1_t;

typedef struct uim_periodic_source_config_v1 {
  uint32_t struct_size, abi_version;
  uint64_t provider_id;
  uint32_t operation_kind, flags;
  uint64_t period_ns;
  uim_time_point_v1_t first_deadline;
  uint64_t template_size;
  const void *template_bytes;
  uint64_t reserved[2];
} uim_periodic_source_config_v1_t;

typedef struct uim_periodic_source_view_v1 {
  uint32_t struct_size, abi_version, state, reason;
  uint64_t provider_id, source_sequence, next_deadline_ns;
  uint64_t reserved[2];
} uim_periodic_source_view_v1_t;

uint32_t uim_core_runtime_abi_version(void);
uim_status_t uim_core_runtime_open(uim_core_t *,
                                   const uim_core_runtime_config_v1_t *,
                                   uim_core_runtime_t **);
uim_status_t uim_core_runtime_poll(uim_core_runtime_t *,
                                   const uim_time_point_v1_t *, uint64_t,
                                   uim_core_poll_result_v1_t *);
uim_status_t uim_core_runtime_operation_submit(uim_core_runtime_t *, uint64_t,
                                               uint32_t, const void *, uint64_t,
                                               uim_operation_id_v1_t *);
uim_status_t uim_core_runtime_provider_request_next(uim_core_runtime_t *,
                                                    uim_provider_request_v1_t *,
                                                    void *, uint64_t,
                                                    uint64_t *);
uim_status_t uim_core_runtime_provider_respond(uim_core_runtime_t *,
                                               const uim_operation_id_v1_t *,
                                               uint32_t, uint32_t, const void *,
                                               uint64_t);
uim_status_t uim_core_runtime_operation_mark_unknown(
    uim_core_runtime_t *, const uim_operation_id_v1_t *, uint32_t);
uim_status_t uim_core_runtime_operation_status(const uim_core_runtime_t *,
                                               const uim_operation_id_v1_t *,
                                               uim_operation_view_v1_t *);
uim_status_t uim_core_runtime_operation_cancel(uim_core_runtime_t *,
                                               const uim_operation_id_v1_t *);
uim_status_t uim_core_runtime_provider_cancel_next(uim_core_runtime_t *,
                                                   uim_provider_cancel_v1_t *);
uim_status_t uim_core_runtime_completion_peek(const uim_core_runtime_t *,
                                              uim_completion_view_v1_t *);
uim_status_t uim_core_runtime_completion_consume(uim_core_runtime_t *,
                                                 const uim_operation_id_v1_t *,
                                                 void *, uint64_t, uint64_t *);
uim_status_t uim_core_runtime_quiesce(uim_core_runtime_t *);
uim_status_t uim_core_runtime_event_pop(uim_core_runtime_t *,
                                        uim_event_view_v1_t *, void *, uint64_t,
                                        uint64_t *);
uim_status_t uim_core_runtime_cancel_timers(uim_core_runtime_t *, uint64_t *);
uim_status_t uim_core_runtime_close(uim_core_runtime_t **);
uim_status_t
uim_core_runtime_periodic_source_start(uim_core_runtime_t *,
                                       const uim_periodic_source_config_v1_t *,
                                       uim_periodic_source_id_v1_t *);
uim_status_t
uim_core_runtime_periodic_source_stop(uim_core_runtime_t *,
                                      const uim_periodic_source_id_v1_t *);
uim_status_t
uim_core_runtime_periodic_source_status(const uim_core_runtime_t *,
                                        const uim_periodic_source_id_v1_t *,
                                        uim_periodic_source_view_v1_t *);
uim_status_t
uim_core_runtime_periodic_source_release(uim_core_runtime_t *,
                                         const uim_periodic_source_id_v1_t *);

#ifdef __cplusplus
}
#endif
#endif
