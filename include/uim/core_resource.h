#ifndef UIM_CORE_RESOURCE_H
#define UIM_CORE_RESOURCE_H

#include "uim/core_identity.h"
#include "uim/core_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CORE_RESOURCE_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_RESOURCE_MAX_ALLOWED_PEERS_V1 UINT32_C(100)
#define UIM_CORE_RESOURCE_AVAILABILITY_LAST_CONFIRMED_V1 UINT32_C(1)
#define UIM_CORE_RESOURCE_REQUIRED_MESSAGE_PAYLOAD_V1 UINT32_C(228)
#define UIM_CORE_RESOURCE_MAX_QUERY_PAYLOAD_V1 UINT32_C(132)

#define UIM_CORE_MESSAGE_TYPE_RESOURCE_QUERY_V1 UINT32_C(0x7ffe0301)
#define UIM_CORE_MESSAGE_TYPE_RESOURCE_RESULT_V1 UINT32_C(0x7ffe0302)

#define UIM_CORE_RESOURCE_ERR_NOT_FOUND INT32_C(50)
#define UIM_CORE_RESOURCE_ERR_REPLAY INT32_C(51)
#define UIM_CORE_RESOURCE_ERR_ACCESS_DENIED INT32_C(52)
#define UIM_CORE_RESOURCE_QUERY_BYTES_V1 UINT32_C(20)

#define UIM_CORE_RESOURCE_STATUS_OK UINT32_C(0)
#define UIM_CORE_RESOURCE_STATUS_DENIED UINT32_C(1)
#define UIM_CORE_RESOURCE_STATUS_BUSY UINT32_C(2)
#define UIM_CORE_RESOURCE_STATUS_TIMEOUT UINT32_C(3)
#define UIM_CORE_RESOURCE_STATUS_UNAVAILABLE UINT32_C(4)

typedef struct uim_core_resource_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t max_in_flight;
  uint64_t response_capacity;
  uint64_t cache_capacity;
  uint64_t cache_ttl_ns;
  uint64_t request_timeout_ns;
  uint64_t reserved[2];
} uim_core_resource_config_v1_t;

typedef struct uim_core_resource_peer_v1 {
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t reserved[2];
} uim_core_resource_peer_v1_t;

/* A snapshot of resources owned and measured by the real Device Core.
 * Simulator virtual energy and network reachability are separate inputs;
 * this structure never presents virtual energy as physical power. The snapshot
 * exposes no process or hardware telemetry. */
typedef struct uim_core_resource_snapshot_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint32_t runtime_state;
  uint32_t reserved0;
  uint64_t time_domain_id;
  uint64_t epoch_id;
  uint64_t observed_at_ns;
  uint64_t memory_budget_bytes;
  uint64_t memory_committed_bytes;
  uint64_t memory_available_bytes;
  uint64_t operation_capacity;
  uint64_t active_operations;
  uint64_t completion_capacity;
  uint64_t reserved_completion_slots;
  uint64_t capability_capacity;
  uint64_t capability_count;
  uint64_t reserved[2];
} uim_core_resource_snapshot_v1_t;

typedef struct uim_core_resource_response_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint32_t status;
  uint32_t reserved0;
  uint8_t source_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t source_session_generation;
  uint64_t request_id;
  uim_core_resource_snapshot_v1_t snapshot;
  uint64_t reserved[2];
} uim_core_resource_response_v1_t;

#define UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1 UINT32_C(0x00010000)
typedef struct uim_core_resource_cache_entry_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint32_t availability;
  uint32_t reserved0;
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t session_generation;
  uint64_t observed_at_ns;
  uint64_t expires_at_ns;
  uim_core_resource_snapshot_v1_t snapshot;
  uint64_t reserved[2];
} uim_core_resource_cache_entry_v1_t;

/* Read Core-owned allocator, operation, completion and Capability Registry
 * state. Read-only in RUNNING and STOPPED; time must match this Runtime. */
uim_status_t uim_core_runtime_resource_snapshot(
    const uim_core_runtime_t *, const uim_time_point_v1_t *,
    uim_core_resource_snapshot_v1_t *);

/* Configure a bounded default-deny exchange once in READY state. The
 * allowlist is copied into fixed Core-owned storage. */
uim_status_t uim_core_runtime_resource_configure(
    uim_core_runtime_t *, const uim_core_resource_config_v1_t *,
    const uim_core_resource_peer_v1_t *, uint64_t allowed_peer_count);
uim_status_t uim_core_runtime_resource_query(
    uim_core_runtime_t *, const uint8_t peer_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    const uim_time_point_v1_t *, uint64_t *out_request_id);
/* Times out pending read-only queries during normal Poll. A timeout means
 * resource state is unknown; it does not mark the peer unavailable. */
uim_status_t uim_core_runtime_resource_response_next(
    uim_core_runtime_t *, uim_core_resource_response_v1_t *);
uim_status_t uim_core_runtime_resource_cache_count(
    const uim_core_runtime_t *, const uim_time_point_v1_t *, uint64_t *out_count);
uim_status_t uim_core_runtime_resource_cache_at(
    const uim_core_runtime_t *, const uim_time_point_v1_t *, uint64_t index,
    uim_core_resource_cache_entry_v1_t *);

#ifdef __cplusplus
}
#endif
#endif
