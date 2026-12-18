#ifndef UIM_CORE_IDENTITY_H
#define UIM_CORE_IDENTITY_H

#include "uim/core_messaging.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CORE_IDENTITY_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_IDENTITY_DEVICE_ID_BYTES UINT32_C(16)
#define UIM_CORE_IDENTITY_PUBLIC_KEY_BYTES UINT32_C(32)
#define UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES UINT32_C(32)
#define UIM_CORE_IDENTITY_SIGNATURE_BYTES UINT32_C(64)
#define UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1 UINT32_C(96)
#define UIM_CORE_IDENTITY_MAX_TRUSTED_DEVICES_V1 UINT32_C(100)
#define UIM_CORE_IDENTITY_ERR_AUTHENTICATION INT32_C(32)
#define UIM_CORE_IDENTITY_ERR_REPLAY INT32_C(33)
#define UIM_CORE_IDENTITY_ERR_AUTH_REQUIRED INT32_C(34)
#define UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR INT32_C(35)

#define UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 UINT32_C(0x7fff0001)
#define UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 UINT32_C(0x7fff0002)

typedef struct uim_identity_trusted_device_v1 {
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t public_key[UIM_CORE_IDENTITY_PUBLIC_KEY_BYTES];
  uint64_t reserved[2];
} uim_identity_trusted_device_v1_t;

typedef struct uim_core_identity_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint8_t local_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t local_private_seed[UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES];
  uint64_t max_neighbors;
  uint64_t hello_interval_ns;
  uint64_t neighbor_lease_ns;
  uint64_t reserved[2];
} uim_core_identity_config_v1_t;

typedef struct uim_core_identity_neighbor_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t transport_address;
  uint64_t session_generation;
  uint64_t last_message_sequence;
  uint64_t expires_at_ns;
  uint64_t reserved[2];
} uim_core_identity_neighbor_v1_t;

typedef struct uim_core_authenticated_message_view_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint32_t message_type;
  uint32_t flags;
  uint8_t source_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint64_t source_address;
  uint64_t destination_address;
  uint64_t session_generation;
  uint64_t sequence;
  uint64_t payload_size;
  uint64_t reserved[2];
} uim_core_authenticated_message_view_v1_t;

uint32_t uim_core_identity_abi_version(void);

/* Configure before Core start. Trusted IDs and Ed25519 public keys are copied
 * into finite Core-owned storage. The private seed is simulation/test
 * material in the current product stage; this API is not a production key
 * provisioning or rotation mechanism. */
uim_status_t uim_core_runtime_identity_configure(
    uim_core_runtime_t *, const uim_core_identity_config_v1_t *,
    const uim_identity_trusted_device_v1_t *, uint64_t trusted_device_count);

/* Drive at the Core's logical clock. One due signed Hello is emitted per call;
 * delayed calls do not catch up with a burst. */
uim_status_t uim_core_runtime_identity_poll(
    uim_core_runtime_t *, const uim_time_point_v1_t *now);

/* Notify Identity of an authenticated host wake boundary. This emits at most
 * one normal signed Hello and restarts the periodic schedule; it does not
 * change trust, session generation, or replay state by itself. */
uim_status_t uim_core_runtime_identity_wake(
    uim_core_runtime_t *, const uim_time_point_v1_t *now);

uim_status_t uim_core_runtime_identity_neighbor_count(
    const uim_core_runtime_t *, const uim_time_point_v1_t *now,
    uint64_t *out_count);
uim_status_t uim_core_runtime_identity_neighbor_at(
    const uim_core_runtime_t *, const uim_time_point_v1_t *now,
    uint64_t index, uim_core_identity_neighbor_v1_t *out_neighbor);

/* When Identity is configured, the legacy message send path signs payloads
 * and the receive path verifies signatures/replay before returning them. This
 * view additionally returns the authenticated logical identity. */
uim_status_t uim_core_runtime_authenticated_message_receive(
    uim_core_runtime_t *, uim_core_authenticated_message_view_v1_t *,
    void *payload, uint64_t payload_capacity, uint64_t *out_required);

#ifdef __cplusplus
}
#endif
#endif
