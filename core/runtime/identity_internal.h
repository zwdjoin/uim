#ifndef UIM_CORE_IDENTITY_INTERNAL_H
#define UIM_CORE_IDENTITY_INTERNAL_H

#include "uim/core_identity.h"
#include "memory_internal.h"

#include <stddef.h>

typedef struct uim_core_identity_manager uim_core_identity_manager_t;

typedef struct uim_identity_message_info {
  uint32_t message_type;
  uint8_t source_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  const unsigned char *payload;
  size_t payload_size;
} uim_identity_message_info_t;

typedef struct uim_identity_acceptance {
  void *peer;
  uint64_t session_generation;
  uint64_t highest_sequence;
  uint64_t replay_window;
  uint64_t transport_address;
  uint64_t expires_at_ns;
  uint64_t accepted_at_ns;
  unsigned char has_session;
  unsigned char active_neighbor;
  unsigned char is_hello;
} uim_identity_acceptance_t;

uim_status_t uim_identity_open(uim_core_runtime_t *,
                               const uim_core_identity_config_v1_t *,
                               const uim_identity_trusted_device_v1_t *,
                               size_t, uim_core_identity_manager_t **);
uim_status_t uim_identity_close(uim_core_identity_manager_t **);
int uim_identity_is_configured(const uim_core_identity_manager_t *);
uim_status_t uim_identity_sign(
    const uim_core_identity_manager_t *, uint64_t source_address,
    uint64_t destination_address, uint64_t session_generation,
    uint64_t sequence, uint32_t message_type, const void *payload,
    size_t payload_size, unsigned char *out_envelope,
    size_t envelope_capacity, size_t *out_envelope_size);
uim_status_t uim_identity_unpack(const unsigned char *, size_t,
                                 uim_identity_message_info_t *);
uim_status_t uim_core_runtime_message_send_identity_hello(
    uim_core_runtime_t *);
uim_status_t uim_identity_verify(
    uim_core_identity_manager_t *, uint64_t source_address,
    uint64_t destination_address, uint64_t session_generation,
    uint64_t sequence, const unsigned char *envelope, size_t envelope_size,
    uint64_t local_address, uint64_t now_ns,
    uim_identity_message_info_t *out_info,
    uim_identity_acceptance_t *out_acceptance);
/* Verifies a trusted origin-signed message carried by authenticated relays.
 * It does not require the origin to be a direct neighbor. */
uim_status_t uim_identity_verify_origin(
    uim_core_identity_manager_t *, uint64_t source_address,
    uint64_t destination_address, uint64_t session_generation,
    uint64_t sequence, const unsigned char *envelope, size_t envelope_size,
    uint64_t now_ns, uim_identity_message_info_t *out_info,
    uim_identity_acceptance_t *out_acceptance);
/* Cryptographically verifies an already-seen origin frame for idempotent
 * discovery retry handling. Call only after matching a bounded seen key; this
 * never returns a replay-window acceptance and must not be committed. */
uim_status_t uim_identity_verify_origin_retransmission(
    uim_core_identity_manager_t *, uint64_t source_address,
    uint64_t destination_address, uint64_t session_generation,
    uint64_t sequence, const unsigned char *envelope, size_t envelope_size,
    uint64_t now_ns, uim_identity_message_info_t *out_info);
void uim_identity_commit(uim_core_identity_manager_t *,
                         const uim_identity_acceptance_t *);
int uim_identity_address_is_neighbor(const uim_core_identity_manager_t *,
                                     uint64_t address, uint64_t now_ns);
int uim_identity_resolve_peer(const uim_core_identity_manager_t *,
    const uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES], uint64_t now_ns,
    uint64_t *out_address, uint64_t *out_session_generation);
int uim_identity_local_device_id(const uim_core_identity_manager_t *,
    uint8_t out_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES]);
uim_status_t uim_identity_poll(uim_core_runtime_t *,
                               uim_core_identity_manager_t *,
                               const uim_time_point_v1_t *now);
uim_status_t uim_identity_neighbor_count(
    const uim_core_identity_manager_t *, const uim_time_point_v1_t *,
    uint64_t *out_count);
uim_status_t uim_identity_neighbor_at(
    const uim_core_identity_manager_t *, const uim_time_point_v1_t *,
    uint64_t index, uim_core_identity_neighbor_v1_t *out_neighbor);

#endif
