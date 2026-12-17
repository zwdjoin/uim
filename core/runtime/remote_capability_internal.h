#ifndef UIM_CORE_REMOTE_CAPABILITY_INTERNAL_H
#define UIM_CORE_REMOTE_CAPABILITY_INTERNAL_H

#include "capability_registry_internal.h"
#include "identity_internal.h"
#include "operation_internal.h"
#include "uim/core_remote_capability.h"

typedef struct uim_remote_capability_manager uim_remote_capability_manager_t;

uim_status_t uim_remote_capability_open(
    uim_core_runtime_t *, const uim_core_remote_capability_config_v1_t *,
    const uim_core_remote_capability_peer_v1_t *, size_t,
    uim_remote_capability_manager_t **);
uim_status_t uim_remote_capability_close(
    uim_remote_capability_manager_t **);
uim_status_t uim_remote_capability_preflight_close(
    const uim_remote_capability_manager_t *);
uim_status_t uim_remote_capability_quiesce(
    uim_remote_capability_manager_t *);
int uim_remote_capability_next_deadline(
    const uim_remote_capability_manager_t *, uint64_t *out_deadline_ns);
uim_status_t uim_remote_capability_handle(
    uim_core_runtime_t *, uim_remote_capability_manager_t *,
    const uim_identity_message_info_t *, uint64_t source_address,
    uint64_t source_session, uint64_t now_ns, int *out_handled);
uim_status_t uim_remote_capability_poll(
    uim_core_runtime_t *, uim_remote_capability_manager_t *, uint64_t now_ns);
uim_status_t uim_remote_capability_query(
    uim_core_runtime_t *, uim_remote_capability_manager_t *,
    const uint8_t *, uint32_t, const uim_time_point_v1_t *, uint64_t *);
uim_status_t uim_remote_capability_invoke(
    uim_core_runtime_t *, uim_remote_capability_manager_t *,
    const uim_remote_capability_reference_v1_t *, uint32_t,
    const uim_time_point_v1_t *, uint64_t *);
uim_status_t uim_remote_capability_retry(
    uim_core_runtime_t *, uim_remote_capability_manager_t *, uint64_t,
    const uim_time_point_v1_t *);
uim_status_t uim_remote_capability_response_next(
    uim_remote_capability_manager_t *, uim_core_remote_capability_response_v1_t *);
uim_status_t uim_remote_capability_cache_count(
    const uim_core_runtime_t *, const uim_remote_capability_manager_t *,
    const uim_time_point_v1_t *, uint64_t *);
uim_status_t uim_remote_capability_cache_at(
    const uim_core_runtime_t *, const uim_remote_capability_manager_t *,
    const uim_time_point_v1_t *, uint64_t,
    uim_core_remote_capability_cache_entry_v1_t *);

#endif
