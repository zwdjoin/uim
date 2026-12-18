#ifndef UIM_CORE_REMOTE_CAPABILITY_H
#define UIM_CORE_REMOTE_CAPABILITY_H

#include "uim/core_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_REMOTE_CAPABILITY_MAX_ALLOWED_PEERS_V1 UINT32_C(100)
#define UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1 UINT32_C(2)
#define UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1 UINT32_C(8)
#define UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1 UINT32_C(4)
#define UIM_CORE_REMOTE_CAPABILITY_MAX_QUERY_PAYLOAD_V1 UINT32_C(132)
/* V2 binds the caller generation to each response. One descriptor per page
 * keeps its maximum authenticated frame within the existing V1 budget. */
#define UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V2 UINT32_C(1)
#define UIM_CORE_REMOTE_CAPABILITY_MAX_QUERY_PAYLOAD_V2 UINT32_C(92)
#define UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V1 \
  (UIM_CORE_REMOTE_CAPABILITY_MAX_QUERY_PAYLOAD_V1 + \
   UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1)
#define UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V2 \
  ((UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V1 > \
    (UIM_CORE_REMOTE_CAPABILITY_MAX_QUERY_PAYLOAD_V2 + \
     UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1)) \
       ? UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V1 \
       : (UIM_CORE_REMOTE_CAPABILITY_MAX_QUERY_PAYLOAD_V2 + \
          UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1))

#define UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1 UINT32_C(1)
#define UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1 UINT32_C(2)
#define UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1 UINT32_C(3)
#define UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1 UINT32_C(1)
#define UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_PERCENT_V1 UINT32_C(2)
#define UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_PASCAL_V1 UINT32_C(3)

#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V1 UINT32_C(0x7ffe0101)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_RESULT_V1 UINT32_C(0x7ffe0102)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V1 UINT32_C(0x7ffe0103)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V1 UINT32_C(0x7ffe0104)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_V2 UINT32_C(0x7ffe0201)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_QUERY_RESULT_V2 UINT32_C(0x7ffe0202)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_V2 UINT32_C(0x7ffe0203)
#define UIM_CORE_MESSAGE_TYPE_REMOTE_CAPABILITY_INVOKE_RESULT_V2 UINT32_C(0x7ffe0204)
/* V1 remains accepted for wire compatibility. Current runtimes originate V2
 * requests so each signed response is bound to the requester's session. */

#define UIM_CORE_REMOTE_CAPABILITY_ERR_ACCESS_DENIED INT32_C(40)
#define UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE INT32_C(41)
#define UIM_CORE_REMOTE_CAPABILITY_ERR_UNSUPPORTED INT32_C(42)
#define UIM_CORE_REMOTE_CAPABILITY_ERR_REPLAY INT32_C(43)
#define UIM_CORE_REMOTE_CAPABILITY_ERR_NOT_FOUND INT32_C(44)

typedef struct uim_core_remote_capability_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t max_in_flight;
  uint64_t response_capacity;
  uint64_t dedupe_capacity;
  uint64_t reference_capacity;
  uint64_t dedupe_ttl_ns;
  uint64_t reserved[2];
} uim_core_remote_capability_config_v1_t;

typedef struct uim_core_remote_capability_peer_v1 {
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t reserved[2];
} uim_core_remote_capability_peer_v1_t;

/* A remote token is scoped to device_id + session_generation. It is not a
 * Core-local Capability ID and is invalid after that device's session ends. */
typedef struct uim_remote_capability_reference_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t session_generation;
  uint64_t remote_token;
  uint32_t capability_kind;
  uint32_t operation_kind_count;
  uint32_t operation_kinds[UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1];
  uint64_t reserved[2];
} uim_remote_capability_reference_v1_t;

typedef struct uim_remote_capability_descriptor_v1 {
  uint64_t remote_token;
  uint32_t capability_kind;
  uint32_t operation_kind_count;
  uint32_t operation_kinds[UIM_CORE_REMOTE_CAPABILITY_MAX_OPERATION_KINDS_V1];
} uim_remote_capability_descriptor_v1_t;

typedef struct uim_core_remote_capability_response_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint32_t response_kind;
  uint32_t status;
  uint8_t source_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  /* Zero only for a QUERY/TIMEOUT whose remote session was never observed. */
  uint64_t source_session_generation;
  uint64_t request_id;
  uint32_t cursor;
  uint32_t next_cursor;
  uint32_t capability_count;
  uint32_t operation_kind;
  uint32_t result_code;
  uint32_t result_size;
  uint8_t result[UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1];
  uim_remote_capability_descriptor_v1_t
      capabilities[UIM_CORE_REMOTE_CAPABILITY_QUERY_PAGE_SIZE_V1];
  uint64_t reserved[2];
} uim_core_remote_capability_response_v1_t;

#define UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_REMOTE_CAPABILITY_AVAILABILITY_LAST_CONFIRMED_V1 UINT32_C(1)

/* A bounded, time-limited view of an authenticated remote query result. The
 * availability value means the peer declared this capability in the signed
 * query response and the cache lease has not expired; it is not a guarantee
 * that a later operation will succeed. */
typedef struct uim_core_remote_capability_cache_entry_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uim_remote_capability_reference_v1_t reference;
  uint64_t observed_at_ns;
  uint64_t expires_at_ns;
  uint32_t availability;
  uint32_t reserved;
  uint64_t reserved64[2];
} uim_core_remote_capability_cache_entry_v1_t;

#define UIM_CORE_REMOTE_CAPABILITY_RESPONSE_QUERY_V1 UINT32_C(1)
#define UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 UINT32_C(2)

#define UIM_CORE_REMOTE_CAPABILITY_STATUS_OK UINT32_C(0)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_ACCESS_DENIED UINT32_C(1)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_STALE_REFERENCE UINT32_C(2)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_UNSUPPORTED UINT32_C(3)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_BUSY UINT32_C(4)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_FAILED UINT32_C(5)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_UNKNOWN UINT32_C(6)
#define UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT UINT32_C(7)

uint32_t uim_core_remote_capability_abi_version(void);

/* Configure once in READY state after messaging, Identity, Provider and
 * Capability registries. Access is default-deny; the allowlist is copied into
 * fixed Core-owned storage. All calls are externally serialized. */
uim_status_t uim_core_runtime_remote_capability_configure(
    uim_core_runtime_t *, const uim_core_remote_capability_config_v1_t *,
    const uim_core_remote_capability_peer_v1_t *, uint64_t allowed_peer_count);

/* Query an authenticated logical device ID. If routing is configured, the
 * query and reply may cross multiple authenticated links. cursor/next_cursor
 * page the destination Core Capability Registry; descriptor parameters and
 * local Capability IDs are never disclosed. */
uim_status_t uim_core_runtime_remote_capability_query(
    uim_core_runtime_t *, const uint8_t peer_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    uint32_t cursor, const uim_time_point_v1_t *, uint64_t *out_request_id);

/* Built-in v1 operations are parameter-free, read-only environmental
 * observations (temperature, relative humidity, or pressure). The supplied
 * reference must come from a successful query result and match the peer
 * session. Results are signed int32 values in the operation's named unit. */
uim_status_t uim_core_runtime_remote_capability_invoke(
    uim_core_runtime_t *, const uim_remote_capability_reference_v1_t *,
    uint32_t operation_kind, const uim_time_point_v1_t *,
    uint64_t *out_request_id);

/* Retransmits the exact pending application request with a new signed message
 * sequence and the same request ID; server-side deduplication prevents a
 * repeated provider operation. */
uim_status_t uim_core_runtime_remote_capability_retry(
    uim_core_runtime_t *, uint64_t request_id,
    const uim_time_point_v1_t *);

/* out must be initialized with struct_size and abi_version. Query responses
 * yield a reference only for the authenticated peer/session shown in that
 * response; invoke copies and validates that binding against Core-owned state. */
uim_status_t uim_core_runtime_remote_capability_response_next(
    uim_core_runtime_t *, uim_core_remote_capability_response_v1_t *);

/* Enumerates successful, authenticated query results retained in the bounded
 * Core cache. Expired entries are excluded at the supplied local time. */
uim_status_t uim_core_runtime_remote_capability_cache_count(
    const uim_core_runtime_t *, const uim_time_point_v1_t *,
    uint64_t *out_count);
uim_status_t uim_core_runtime_remote_capability_cache_at(
    const uim_core_runtime_t *, const uim_time_point_v1_t *, uint64_t index,
    uim_core_remote_capability_cache_entry_v1_t *out_entry);

#ifdef __cplusplus
}
#endif
#endif
