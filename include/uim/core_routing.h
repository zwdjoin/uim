#ifndef UIM_CORE_ROUTING_H
#define UIM_CORE_ROUTING_H

#include "uim/core_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CORE_ROUTING_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_ROUTED_MESSAGE_MAX_PAYLOAD_V1 UINT64_C(512)
#define UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1 (UINT64_MAX - UINT64_C(1))

/* Reserved authenticated protocol message kinds. Applications must not send
 * these directly; the Runtime creates them for route discovery/forwarding. */
#define UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 UINT32_C(0x7fff0011)
#define UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1 UINT32_C(0x7fff0014)

typedef struct uim_core_routing_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t route_capacity;
  uint64_t discovery_capacity;
  uint64_t pending_capacity;
  uint64_t duplicate_capacity;
  uint64_t max_hops;
  uint64_t route_lease_ns;
  uint64_t pending_timeout_ns;
  uint64_t reserved[2];
} uim_core_routing_config_v1_t;

typedef struct uim_core_routing_metrics_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t discovery_started;
  uint64_t discovery_forwarded;
  uint64_t route_hits;
  uint64_t messages_forwarded;
  uint64_t messages_delivered;
  uint64_t duplicates_dropped;
  uint64_t ttl_dropped;
  uint64_t pending_queued;
  uint64_t pending_expired;
  uint64_t capacity_dropped;
  uint64_t route_count;
  uint64_t pending_count;
  uint64_t discovery_count;
  uint64_t reserved[2];
} uim_core_routing_metrics_v1_t;

uint32_t uim_core_routing_abi_version(void);

/* Configure after Messaging and Identity, before Core start. All route,
 * duplicate, reverse-discovery and pending-message storage is fixed-capacity
 * and allocated from this Core's memory budget. Multi-hop messages are limited
 * to 512 application bytes. Each Core discovers routes only by authenticated
 * neighbor forwarding; it does not receive Simulator topology information.
 * Route leases use the receiving Core's local clock and are never compared
 * across devices. Pending discovery and forwarding progress is driven by
 * identity_poll, one bounded pending action per call. UIM_OK from send means
 * local acceptance, not remote delivery or business completion. */
uim_status_t uim_core_runtime_routing_configure(
    uim_core_runtime_t *, const uim_core_routing_config_v1_t *);

/* Sends an end-to-end identity-signed application message to a logical device
 * ID. The ID is included in the signed frame. Locators are learned only from
 * authenticated direct neighbors and are used solely as next-hop transport
 * addresses. Unknown routes use bounded discovery/pending storage. UIM_OK
 * means local acceptance, not remote delivery. */
uim_status_t uim_core_runtime_routed_message_send(
    uim_core_runtime_t *,
    const uint8_t destination_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    uint32_t message_type,
    const void *payload, uint64_t payload_size,
    uim_core_message_id_v1_t *out_id);

/* Metrics distinguish local route forwarding and destination inbox acceptance
 * from single-hop transport counters and application/Operation completion. */
uim_status_t uim_core_runtime_routing_metrics(
    const uim_core_runtime_t *, uim_core_routing_metrics_v1_t *out_metrics);

#ifdef __cplusplus
}
#endif
#endif
