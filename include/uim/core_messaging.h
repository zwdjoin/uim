#ifndef UIM_CORE_MESSAGING_H
#define UIM_CORE_MESSAGING_H

#include "uim/core_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CORE_MESSAGING_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CORE_MESSAGE_WIRE_VERSION_1 UINT16_C(1)
#define UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1 UINT32_C(56)
#define UIM_CORE_MESSAGE_MAX_PAYLOAD_V1 UINT64_C(1024)
#define UIM_CORE_MESSAGE_MAX_FRAME_V1 UINT64_C(1080)
#define UIM_CORE_MESSAGE_BROADCAST_ADDRESS UINT64_MAX

typedef struct uim_core_messaging_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t local_address;
  uint64_t session_generation;
  uint64_t outbound_capacity;
  uint64_t inbound_capacity;
  uint64_t max_payload_bytes;
  uint64_t reserved[2];
} uim_core_messaging_config_v1_t;

typedef struct uim_core_message_id_v1 {
  uint64_t source_address;
  uint64_t session_generation;
  uint64_t sequence;
  uint64_t reserved;
} uim_core_message_id_v1_t;

typedef struct uim_core_message_view_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint32_t message_type;
  uint32_t flags;
  uint64_t source_address;
  uint64_t destination_address;
  uint64_t session_generation;
  uint64_t sequence;
  uint64_t payload_size;
  uint64_t reserved[2];
} uim_core_message_view_v1_t;

uint32_t uim_core_messaging_abi_version(void);

/* Configure once after Runtime open and before Core start. Queues are
 * Core-owned, fixed-capacity, and externally serialized. Addresses are
 * transport locators, not authenticated device identities. */
uim_status_t uim_core_runtime_messaging_configure(
    uim_core_runtime_t *, const uim_core_messaging_config_v1_t *);

/* Sends to a current-link transport locator only. This API never performs
 * multi-hop routing. Use core_routing.h and a logical Device ID for routed
 * delivery. UIM_OK means bounded local acceptance, not remote delivery. */
uim_status_t uim_core_runtime_message_send(
    uim_core_runtime_t *, uint64_t destination_address, uint32_t message_type,
    const void *payload, uint64_t payload_size,
    uim_core_message_id_v1_t *out_id);

/* Peek preserves the outbox head. On BUFFER_TOO_SMALL only *required is
 * written. After a transport has copied/accepted the complete frame, consume
 * the matching head ID exactly once. */
uim_status_t uim_core_runtime_message_outbound_peek(
    const uim_core_runtime_t *, uim_core_message_view_v1_t *, void *frame,
    uint64_t frame_capacity, uint64_t *required);
uim_status_t uim_core_runtime_message_outbound_consume(
    uim_core_runtime_t *, const uim_core_message_id_v1_t *);

/* Called by a transport with one complete v1 wire frame. UIM_OK means the
 * destination Core accepted the frame into its bounded inbox; it does not
 * mean the application processed it. */
uim_status_t uim_core_runtime_message_deliver(
    uim_core_runtime_t *, const void *frame, uint64_t frame_size);
/* Time-aware variant for authenticated identity/neighbor processing. The
 * timestamp must use this Runtime's configured domain and epoch. */
uim_status_t uim_core_runtime_message_deliver_at(
    uim_core_runtime_t *, const void *frame, uint64_t frame_size,
    const uim_time_point_v1_t *received_at);

/* Reads and consumes one application message. BUFFER_TOO_SMALL preserves the
 * inbox head. The returned source address is unauthenticated in v1. */
uim_status_t uim_core_runtime_message_receive(
    uim_core_runtime_t *, uim_core_message_view_v1_t *, void *payload,
    uint64_t payload_capacity, uint64_t *required);

#ifdef __cplusplus
}
#endif
#endif
