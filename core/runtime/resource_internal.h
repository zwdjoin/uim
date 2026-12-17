#ifndef UIM_CORE_RESOURCE_INTERNAL_H
#define UIM_CORE_RESOURCE_INTERNAL_H

#include "uim/core_resource.h"
#include "identity_internal.h"

typedef struct uim_resource_manager uim_resource_manager_t;

uim_status_t uim_resource_open(uim_core_runtime_t *,
    const uim_core_resource_config_v1_t *, const uim_core_resource_peer_v1_t *,
    size_t, uim_resource_manager_t **);
uim_status_t uim_resource_close(uim_resource_manager_t **);
uim_status_t uim_resource_preflight_close(const uim_resource_manager_t *);
uim_status_t uim_resource_quiesce(uim_core_runtime_t *, uim_resource_manager_t *);
uim_status_t uim_resource_poll(uim_resource_manager_t *, uint64_t);
int uim_resource_next_deadline(const uim_resource_manager_t *, uint64_t *);
uim_status_t uim_resource_handle(uim_core_runtime_t *, uim_resource_manager_t *,
    const uim_identity_message_info_t *, uint64_t source_session,
    uint64_t now_ns, int *out_handled);
uim_status_t uim_resource_snapshot(const uim_core_runtime_t *,
    const uim_time_point_v1_t *, uim_core_resource_snapshot_v1_t *);
uim_status_t uim_resource_query(uim_core_runtime_t *, uim_resource_manager_t *,
    const uint8_t *, const uim_time_point_v1_t *, uint64_t *);
uim_status_t uim_resource_response_next(uim_resource_manager_t *,
    uim_core_resource_response_v1_t *);
uim_status_t uim_resource_cache_count(const uim_core_runtime_t *,
    const uim_resource_manager_t *, const uim_time_point_v1_t *, uint64_t *);
uim_status_t uim_resource_cache_at(const uim_core_runtime_t *,
    const uim_resource_manager_t *, const uim_time_point_v1_t *, uint64_t,
    uim_core_resource_cache_entry_v1_t *);

#endif
