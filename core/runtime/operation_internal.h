#ifndef UIM_CORE_OPERATION_INTERNAL_H
#define UIM_CORE_OPERATION_INTERNAL_H

#include "handle_internal.h"
#include "provider_registry_internal.h"

typedef struct uim_operation_manager uim_operation_manager_t;
typedef uim_handle_t uim_operation_handle_t;

typedef enum uim_operation_state {
  UIM_OPERATION_ACCEPTED,
  UIM_OPERATION_RUNNING,
  UIM_OPERATION_CANCEL_REQUESTED,
  UIM_OPERATION_COMPLETED,
  UIM_OPERATION_FAILED,
  UIM_OPERATION_CANCELLED,
  UIM_OPERATION_OUTCOME_UNKNOWN
} uim_operation_state_t;

typedef enum uim_operation_result_kind {
  UIM_OPERATION_RESULT_SUCCESS,
  UIM_OPERATION_RESULT_FAILURE,
  UIM_OPERATION_RESULT_CANCELLED
} uim_operation_result_kind_t;

typedef enum uim_operation_status {
  UIM_OPERATION_OK,
  UIM_OPERATION_EMPTY,
  UIM_OPERATION_INVALID,
  UIM_OPERATION_INVALID_CONFIG,
  UIM_OPERATION_INVALID_HANDLE,
  UIM_OPERATION_FULL,
  UIM_OPERATION_COMPLETION_FULL,
  UIM_OPERATION_EXHAUSTED,
  UIM_OPERATION_TOO_LARGE,
  UIM_OPERATION_TOO_SMALL,
  UIM_OPERATION_BUDGET_EXCEEDED,
  UIM_OPERATION_NO_MEMORY,
  UIM_OPERATION_OVERFLOW,
  UIM_OPERATION_BUSY,
  UIM_OPERATION_INVALID_STATE,
  UIM_OPERATION_DUPLICATE,
  UIM_OPERATION_INTERNAL
} uim_operation_status_t;

uim_operation_status_t uim_operation_manager_open(uim_core_t *owner,
    uim_handle_registry_t *handles, size_t operation_capacity,
    size_t completion_capacity, size_t max_request_bytes,
    size_t max_result_bytes, uim_operation_manager_t **out);
int uim_operation_manager_belongs_to(const uim_operation_manager_t *,
                                    const uim_core_t *);
uim_operation_status_t uim_operation_submit(uim_operation_manager_t *manager,
    uint32_t kind, const void *request, size_t request_size,
    uim_operation_handle_t *out_handle);
uim_operation_status_t uim_operation_submit_provider(uim_operation_manager_t *,
    uint64_t, uint32_t, uint64_t, const void *, size_t,
    uim_operation_handle_t *);
uim_operation_status_t uim_operation_next_provider_request(
    uim_operation_manager_t *, uint64_t *, uim_operation_handle_t *,
    uint64_t *, uint64_t *, uint32_t *, size_t *, void *, size_t, size_t *);
uim_operation_status_t uim_operation_provider_cancel_next(
    const uim_operation_manager_t *, uint64_t *, uim_operation_handle_t *,
    uint64_t *, uint64_t *, uint32_t *);
int uim_operation_lookup_id(const uim_operation_manager_t *,
    uim_operation_handle_t, uint64_t *, uint64_t *, uint32_t *, size_t *,
    size_t *, uim_operation_state_t *);
int uim_operation_handle_from_public_id(const uim_operation_manager_t *,
    uint64_t, uint64_t, uim_operation_handle_t *);
int uim_operation_public_id(const uim_operation_manager_t *,
    uim_operation_handle_t, uint64_t *, uint64_t *);
int uim_operation_result_code(const uim_operation_manager_t *,
    uim_operation_handle_t, uint32_t *);
uim_operation_status_t uim_operation_mark_running(uim_operation_manager_t *,
    uim_operation_handle_t);
uim_operation_status_t uim_operation_cancel_request(uim_operation_manager_t *,
    uim_operation_handle_t);
uim_operation_status_t uim_operation_mark_unknown(uim_operation_manager_t *,
    uim_operation_handle_t, uint32_t reason);
uim_operation_status_t uim_operation_complete(uim_operation_manager_t *,
    uim_operation_handle_t, uim_operation_result_kind_t, uint32_t result_code,
    const void *result, size_t result_size);
uim_operation_status_t uim_operation_status(
    const uim_operation_manager_t *, uim_operation_handle_t,
    uim_operation_state_t *out_state);
uim_operation_status_t uim_operation_read_result(
    const uim_operation_manager_t *, uim_operation_handle_t, void *buffer,
    size_t capacity, size_t *out_required, uint32_t *out_result_code);
uim_operation_status_t uim_operation_next_completion(
    const uim_operation_manager_t *, uim_operation_handle_t *out_handle,
    uim_operation_state_t *out_final_state, uint64_t *out_completion_sequence);
uim_operation_status_t uim_operation_ack_completion(uim_operation_manager_t *,
    uim_operation_handle_t);
uim_operation_status_t uim_operation_release(uim_operation_manager_t *,
    uim_operation_handle_t);
uim_operation_status_t uim_operation_manager_close(
    uim_operation_manager_t **manager);
uim_operation_status_t uim_operation_manager_preflight_close(
    const uim_operation_manager_t *manager);
void uim_operation_manager_resource_stats(const uim_operation_manager_t *,
    size_t *operation_capacity, size_t *active_operations,
    size_t *completion_capacity, size_t *completion_slots_in_use);
void uim_operation_provider_refs(const uim_operation_manager_t *, uint64_t,
                                 uim_provider_operation_refs_t *);
uim_operation_status_t uim_operation_consume_completion(
    uim_operation_manager_t *, uim_operation_handle_t, void *, size_t, size_t *);

#ifdef UIM_OPERATION_TESTING
int uim_operation_test_sequence(uim_operation_manager_t *, uint64_t);
#endif

#endif
