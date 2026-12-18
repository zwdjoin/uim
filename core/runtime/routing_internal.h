#ifndef UIM_CORE_ROUTING_INTERNAL_H
#define UIM_CORE_ROUTING_INTERNAL_H

#include "uim/core_routing.h"
#include "identity_internal.h"

typedef struct uim_core_routing_manager uim_core_routing_manager_t;

uim_status_t uim_routing_open(uim_core_runtime_t *,
                              const uim_core_routing_config_v1_t *,
                              uim_core_routing_manager_t **);
uim_status_t uim_routing_close(uim_core_routing_manager_t **);
uim_status_t uim_routing_preflight_close(
    const uim_core_routing_manager_t *);
uim_status_t uim_routing_poll(uim_core_runtime_t *,
                              uim_core_routing_manager_t *, uint64_t now_ns,
                              size_t work_budget, size_t *out_work_used,
                              int *out_immediate_work,
                              int *out_next_wake_valid,
                              uint64_t *out_next_wake_ns);
uim_status_t uim_routing_send(uim_core_runtime_t *,
                              uim_core_routing_manager_t *, const uint8_t[16],
                              uint32_t, const void *, size_t,
                              uim_core_message_id_v1_t *);
uim_status_t uim_routing_handle(uim_core_runtime_t *,
                                uim_core_routing_manager_t *,
                                const uim_identity_message_info_t *,
                                uint64_t previous_hop, uint64_t now_ns);
uim_status_t uim_routing_metrics(const uim_core_routing_manager_t *,
                                 uim_core_routing_metrics_v1_t *);
uim_status_t uim_routing_unwrap_application(
    const uim_identity_message_info_t *, uint8_t out_destination_device_id[16],
    uim_identity_message_info_t *out_application);

#endif
