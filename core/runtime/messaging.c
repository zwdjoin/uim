#include "core_runtime_internal.h"
#include "memory_internal.h"
#include "routing_internal.h"
#include "crypto_internal.h"
#include "uim/core_messaging.h"


#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define UIM_MESSAGE_FRAME_HEADER_SIZE ((size_t)UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1)
#define UIM_MESSAGE_FRAME_MAX ((size_t)UIM_CORE_MESSAGE_MAX_FRAME_V1)
#define UIM_MESSAGE_PAYLOAD_MAX ((size_t)UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
#define UIM_CORE_MESSAGE_TYPE_ROUTE_PROOF_INTERNAL UINT32_C(0x7fff0013)

typedef struct decoded_message {
  uint32_t type;
  uint64_t source, destination, session, sequence;
  size_t payload_size;
} decoded_message_t;

static int zeros64(const uint64_t *values, size_t count) {
  size_t i;
  for (i = 0U; i < count; ++i)
    if (values[i] != 0U)
      return 0;
  return 1;
}

static int to_size(uint64_t value, size_t *out) {
  if (out == NULL || value > (uint64_t)SIZE_MAX)
    return 0;
  *out = (size_t)value;
  return 1;
}

static uint16_t read_u16(const unsigned char *p) {
  return (uint16_t)(((uint16_t)p[0] << 8U) | (uint16_t)p[1]);
}

static uint32_t read_u32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
         ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static uint64_t read_u64(const unsigned char *p) {
  uint64_t value = 0U;
  size_t i;
  for (i = 0U; i < 8U; ++i)
    value = (value << 8U) | (uint64_t)p[i];
  return value;
}

static void write_u16(unsigned char *p, uint16_t value) {
  p[0] = (unsigned char)(value >> 8U);
  p[1] = (unsigned char)value;
}

static void write_u32(unsigned char *p, uint32_t value) {
  p[0] = (unsigned char)(value >> 24U);
  p[1] = (unsigned char)(value >> 16U);
  p[2] = (unsigned char)(value >> 8U);
  p[3] = (unsigned char)value;
}

static void write_u64(unsigned char *p, uint64_t value) {
  size_t i;
  for (i = 0U; i < 8U; ++i)
    p[7U - i] = (unsigned char)(value >> (i * 8U));
}

static uim_status_t map_queue(uim_event_queue_status_t status) {
  switch (status) {
  case UIM_EVENT_QUEUE_OK:
    return UIM_OK;
  case UIM_EVENT_QUEUE_EMPTY:
    return UIM_CORE_RUNTIME_ERR_EMPTY;
  case UIM_EVENT_QUEUE_FULL:
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  case UIM_EVENT_QUEUE_TOO_SMALL:
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  case UIM_EVENT_QUEUE_TOO_LARGE:
  case UIM_EVENT_QUEUE_INVALID:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_EVENT_QUEUE_EXHAUSTED:
  case UIM_EVENT_QUEUE_OVERFLOW:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_EVENT_QUEUE_BUDGET_EXCEEDED:
    return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_EVENT_QUEUE_NO_MEMORY:
    return UIM_ERR_OUT_OF_MEMORY;
  case UIM_EVENT_QUEUE_BUSY:
    return UIM_ERR_BUSY;
  case UIM_EVENT_QUEUE_INTERNAL:
  default:
    return UIM_ERR_INTERNAL;
  }
}

static int valid_view_output(const uim_core_message_view_v1_t *view) {
  return view != NULL && view->struct_size == sizeof(*view) &&
         view->abi_version == UIM_CORE_MESSAGING_ABI_VERSION_1 &&
         view->flags == 0U && zeros64(view->reserved, 2U);
}

static void write_view(uim_core_message_view_v1_t *out,
                       const decoded_message_t *message) {
  uim_core_message_view_v1_t value;
  memset(&value, 0, sizeof(value));
  value.struct_size = sizeof(value);
  value.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  value.message_type = message->type;
  value.source_address = message->source;
  value.destination_address = message->destination;
  value.session_generation = message->session;
  value.sequence = message->sequence;
  value.payload_size = (uint64_t)message->payload_size;
  *out = value;
}

static uim_status_t decode_frame(const uim_core_runtime_t *runtime,
                                 const unsigned char *frame,
                                 size_t frame_size,
                                 decoded_message_t *out_message) {
  decoded_message_t value;
  size_t payload_size;
  if (runtime == NULL || frame == NULL || out_message == NULL ||
      frame_size < UIM_MESSAGE_FRAME_HEADER_SIZE ||
      frame_size > UIM_MESSAGE_FRAME_MAX)
    return UIM_ERR_INVALID_ARGUMENT;
  if (frame[0] != (unsigned char)'U' || frame[1] != (unsigned char)'I' ||
      frame[2] != (unsigned char)'M' || frame[3] != (unsigned char)'1' ||
      read_u16(frame + 4U) != UIM_CORE_MESSAGE_WIRE_VERSION_1 ||
      read_u16(frame + 6U) != UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1)
    return UIM_ERR_ABI_MISMATCH;
  if (read_u32(frame + 12U) != 0U || read_u32(frame + 52U) != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  value.type = read_u32(frame + 8U);
  value.source = read_u64(frame + 16U);
  value.destination = read_u64(frame + 24U);
  value.session = read_u64(frame + 32U);
  value.sequence = read_u64(frame + 40U);
  if (read_u32(frame + 48U) > (uint32_t)SIZE_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  payload_size = (size_t)read_u32(frame + 48U);
  if (value.type == 0U || value.source == 0U || value.destination == 0U ||
      value.session == 0U || value.sequence == 0U ||
      payload_size > runtime->message_max_payload ||
      payload_size != frame_size - UIM_MESSAGE_FRAME_HEADER_SIZE)
    return UIM_ERR_INVALID_ARGUMENT;
  value.payload_size = payload_size;
  *out_message = value;
  return UIM_OK;
}

static uim_status_t peek_queue(const uim_event_queue_t *queue,
                               unsigned char *frame, size_t frame_capacity,
                               size_t *out_frame_size) {
  uim_event_view_t event;
  size_t required = 0U;
  const uim_event_queue_status_t status =
      uim_event_queue_peek(queue, &event, frame, frame_capacity, &required);
  if (out_frame_size != NULL &&
      (status == UIM_EVENT_QUEUE_OK || status == UIM_EVENT_QUEUE_TOO_SMALL))
    *out_frame_size = required;
  return map_queue(status);
}

static uim_status_t pop_queue(uim_event_queue_t *queue, unsigned char *frame,
                              size_t frame_capacity, size_t *out_frame_size) {
  uim_event_view_t event;
  size_t required = 0U;
  const uim_event_queue_status_t status =
      uim_event_queue_pop(queue, &event, frame, frame_capacity, &required);
  if (status == UIM_EVENT_QUEUE_OK && out_frame_size != NULL)
    *out_frame_size = required;
  return map_queue(status);
}

uint32_t uim_core_messaging_abi_version(void) {
  return UIM_CORE_MESSAGING_ABI_VERSION_1;
}

uim_status_t uim_core_runtime_messaging_configure(
    uim_core_runtime_t *runtime, const uim_core_messaging_config_v1_t *config) {
  uim_core_state_t state;
  size_t outbound_capacity, inbound_capacity, max_payload;
  size_t max_frame;
  uim_event_queue_t *outbox = NULL;
  uim_event_queue_t *inbox = NULL;
  uim_status_t status;
  if (runtime == NULL || config == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (config->struct_size != sizeof(*config) ||
      config->abi_version != UIM_CORE_MESSAGING_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(config->reserved, 2U) || config->local_address == 0U ||
      config->local_address == UIM_CORE_MESSAGE_BROADCAST_ADDRESS ||
      config->session_generation == 0U || config->outbound_capacity == 0U ||
      config->inbound_capacity == 0U || config->max_payload_bytes == 0U ||
      config->max_payload_bytes > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(config->outbound_capacity, &outbound_capacity) ||
      !to_size(config->inbound_capacity, &inbound_capacity) ||
      !to_size(config->max_payload_bytes, &max_payload) ||
      max_payload > SIZE_MAX - UIM_MESSAGE_FRAME_HEADER_SIZE)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  max_frame = UIM_MESSAGE_FRAME_HEADER_SIZE + max_payload;
  if (runtime->faulted || runtime->messaging_configured)
    return UIM_ERR_INVALID_STATE;
  status = uim_core_get_state(runtime->core, &state);
  if (status != UIM_OK)
    return status;
  if (state != UIM_STATE_READY)
    return UIM_ERR_INVALID_STATE;
  status = map_queue(uim_event_queue_open(runtime->core, outbound_capacity,
                                           max_frame, &outbox));
  if (status != UIM_OK)
    return status;
  status = map_queue(uim_event_queue_open(runtime->core, inbound_capacity,
                                           max_frame, &inbox));
  if (status != UIM_OK) {
    if (uim_event_queue_close(&outbox) != UIM_EVENT_QUEUE_OK)
      return UIM_ERR_INTERNAL;
    return status;
  }
  runtime->message_outbox = outbox;
  runtime->message_inbox = inbox;
  runtime->message_local_address = config->local_address;
  runtime->message_session_generation = config->session_generation;
  runtime->message_next_sequence = UINT64_C(1);
  runtime->message_max_payload = max_payload;
  runtime->messaging_configured = 1U;
  return UIM_OK;
}

static uim_status_t message_send_impl(
    uim_core_runtime_t *runtime, uint64_t destination_address,
    uint32_t message_type, const void *payload, uint64_t payload_size,
    uim_core_message_id_v1_t *out_id, int identity_hello) {
  unsigned char frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  unsigned char envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  uim_core_state_t state;
  size_t size;
  size_t encoded_payload_size = 0U;
  const unsigned char *encoded_payload = (const unsigned char *)payload;
  uint32_t encoded_type = message_type;
  uint64_t sequence;
  uim_status_t status;
  uim_core_message_id_v1_t id;
  if (runtime == NULL || out_id == NULL || destination_address == 0U ||
      message_type == 0U || (payload_size != 0U && payload == NULL))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 &&
      identity_hello != 2)
    return UIM_ERR_INVALID_ARGUMENT;
  if (message_type == UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1 &&
      identity_hello != 2)
    return UIM_ERR_INVALID_ARGUMENT;
  if (message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_PROOF_INTERNAL &&
      identity_hello != 2)
    return UIM_ERR_INVALID_ARGUMENT;
  if (destination_address == UIM_CORE_MESSAGE_BROADCAST_ADDRESS &&
      (!identity_hello || runtime->identity == NULL))
    return UIM_ERR_INVALID_ARGUMENT;
  if (payload_size > (uint64_t)runtime->message_max_payload ||
      payload_size > UINT32_MAX)
    return UIM_ERR_INVALID_ARGUMENT;
  if (runtime->message_sequence_exhausted)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = uim_core_get_state(runtime->core, &state);
  if (status != UIM_OK)
    return status;
  if (state != UIM_STATE_RUNNING || runtime->quiescing)
    return UIM_ERR_INVALID_STATE;
  sequence = runtime->message_next_sequence;
  if (runtime->identity != NULL) {
    if (message_type == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
        (message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 &&
         (identity_hello != 1 || destination_address !=
                                  UIM_CORE_MESSAGE_BROADCAST_ADDRESS)) ||
        (message_type != UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 &&
         (identity_hello == 1 || destination_address ==
                                UIM_CORE_MESSAGE_BROADCAST_ADDRESS ||
          !uim_identity_address_is_neighbor(runtime->identity,
                                            destination_address,
                                            runtime->last_now))))
      return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
    if (payload_size > runtime->message_max_payload -
                           UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1)
      return UIM_ERR_INVALID_ARGUMENT;
    status = uim_identity_sign(runtime->identity,
                               runtime->message_local_address,
                               destination_address,
                               runtime->message_session_generation, sequence,
                               message_type, payload, (size_t)payload_size,
                               envelope, sizeof(envelope),
                               &encoded_payload_size);
    if (status != UIM_OK) return status;
    encoded_type = UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1;
    encoded_payload = envelope;
  }
  size = UIM_MESSAGE_FRAME_HEADER_SIZE +
         (runtime->identity != NULL ? encoded_payload_size
                                    : (size_t)payload_size);
  frame[0] = (unsigned char)'U';
  frame[1] = (unsigned char)'I';
  frame[2] = (unsigned char)'M';
  frame[3] = (unsigned char)'1';
  write_u16(frame + 4U, UIM_CORE_MESSAGE_WIRE_VERSION_1);
  write_u16(frame + 6U, UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1);
  write_u32(frame + 8U, encoded_type);
  write_u32(frame + 12U, 0U);
  write_u64(frame + 16U, runtime->message_local_address);
  write_u64(frame + 24U, destination_address);
  write_u64(frame + 32U, runtime->message_session_generation);
  write_u64(frame + 40U, sequence);
  write_u32(frame + 48U, (uint32_t)(runtime->identity != NULL
                                        ? encoded_payload_size
                                        : (size_t)payload_size));
  write_u32(frame + 52U, 0U);
  if ((runtime->identity != NULL && encoded_payload_size != 0U) ||
      (runtime->identity == NULL && payload_size != 0U))
    memcpy(frame + UIM_MESSAGE_FRAME_HEADER_SIZE, encoded_payload,
           runtime->identity != NULL ? encoded_payload_size
                                     : (size_t)payload_size);
  status = map_queue(uim_event_queue_push(runtime->message_outbox,
                                           encoded_type, frame, size));
  if (status != UIM_OK) {
    uim_crypto_wipe(envelope, sizeof(envelope));
    uim_crypto_wipe(frame, sizeof(frame));
    return status;
  }
  memset(&id, 0, sizeof(id));
  id.source_address = runtime->message_local_address;
  id.session_generation = runtime->message_session_generation;
  id.sequence = sequence;
  *out_id = id;
  if (sequence == UINT64_MAX)
    runtime->message_sequence_exhausted = 1U;
  else
    runtime->message_next_sequence = sequence + 1U;
  uim_crypto_wipe(envelope, sizeof(envelope));
  uim_crypto_wipe(frame, sizeof(frame));
  return UIM_OK;
}

uim_status_t uim_core_runtime_message_send(
    uim_core_runtime_t *runtime, uint64_t destination_address,
    uint32_t message_type, const void *payload, uint64_t payload_size,
    uim_core_message_id_v1_t *out_id) {
  return message_send_impl(runtime, destination_address, message_type, payload,
                           payload_size, out_id, 0);
}

uim_status_t uim_core_runtime_message_send_direct(
    uim_core_runtime_t *runtime, uint64_t destination, uint32_t type,
    const void *payload, uint64_t payload_size,
    uim_core_message_id_v1_t *out_id) {
  return message_send_impl(runtime, destination, type, payload, payload_size,
                           out_id, 0);
}

uim_status_t uim_core_runtime_message_send_routing_protocol(
    uim_core_runtime_t *runtime, uint64_t destination, const void *payload,
    uint64_t payload_size, uim_core_message_id_v1_t *out_id) {
  return message_send_impl(runtime, destination,
      UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1, payload, payload_size,
      out_id, 2);
}

uim_status_t uim_core_runtime_message_sign_frame(
    uim_core_runtime_t *runtime, uint64_t destination, uint32_t type,
    const void *payload, size_t payload_size, unsigned char *out_frame,
    size_t frame_capacity, size_t *out_size,
    uim_core_message_id_v1_t *out_id) {
  unsigned char envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  size_t envelope_size = 0U, frame_size;
  uint64_t sequence;
  uim_core_state_t state;
  uim_status_t status;
  if (runtime == NULL || out_frame == NULL || out_size == NULL || out_id == NULL ||
      destination == 0U || destination == UIM_CORE_MESSAGE_BROADCAST_ADDRESS ||
      type == 0U || type == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
      (payload_size != 0U && payload == NULL))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->identity == NULL ||
      runtime->faulted || runtime->quiescing)
    return UIM_ERR_INVALID_STATE;
  status = uim_core_get_state(runtime->core, &state);
  if (status != UIM_OK) return status;
  if (state != UIM_STATE_RUNNING) return UIM_ERR_INVALID_STATE;
  if (runtime->message_sequence_exhausted)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (payload_size > runtime->message_max_payload -
                         UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  sequence = runtime->message_next_sequence;
  status = uim_identity_sign(runtime->identity, runtime->message_local_address,
      destination, runtime->message_session_generation, sequence, type,
      payload, payload_size, envelope, sizeof(envelope), &envelope_size);
  if (status != UIM_OK) return status;
  frame_size = UIM_MESSAGE_FRAME_HEADER_SIZE + envelope_size;
  if (frame_capacity < frame_size) {
    uim_crypto_wipe(envelope, sizeof(envelope));
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  }
  out_frame[0] = (unsigned char)'U';
  out_frame[1] = (unsigned char)'I';
  out_frame[2] = (unsigned char)'M';
  out_frame[3] = (unsigned char)'1';
  write_u16(out_frame + 4U, UIM_CORE_MESSAGE_WIRE_VERSION_1);
  write_u16(out_frame + 6U, UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1);
  write_u32(out_frame + 8U, UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1);
  write_u32(out_frame + 12U, 0U);
  write_u64(out_frame + 16U, runtime->message_local_address);
  write_u64(out_frame + 24U, destination);
  write_u64(out_frame + 32U, runtime->message_session_generation);
  write_u64(out_frame + 40U, sequence);
  write_u32(out_frame + 48U, (uint32_t)envelope_size);
  write_u32(out_frame + 52U, 0U);
  memcpy(out_frame + UIM_MESSAGE_FRAME_HEADER_SIZE, envelope, envelope_size);
  memset(out_id, 0, sizeof(*out_id));
  out_id->source_address = runtime->message_local_address;
  out_id->session_generation = runtime->message_session_generation;
  out_id->sequence = sequence;
  *out_size = frame_size;
  if (sequence == UINT64_MAX) runtime->message_sequence_exhausted = 1U;
  else runtime->message_next_sequence = sequence + 1U;
  uim_crypto_wipe(envelope, sizeof(envelope));
  return UIM_OK;
}

uim_status_t uim_core_runtime_message_send_identity_hello(
    uim_core_runtime_t *runtime) {
  uim_core_message_id_v1_t id;
  if (runtime == NULL || runtime->identity == NULL)
    return UIM_ERR_INVALID_STATE;
  memset(&id, 0, sizeof(id));
  return message_send_impl(runtime, UIM_CORE_MESSAGE_BROADCAST_ADDRESS,
                           UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1, NULL, 0U,
                           &id, 1);
}

uim_status_t uim_core_runtime_message_outbound_peek(
    const uim_core_runtime_t *runtime, uim_core_message_view_v1_t *view,
    void *frame, uint64_t frame_capacity, uint64_t *required) {
  unsigned char scratch[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  decoded_message_t message;
  size_t capacity, frame_size = 0U;
  uim_status_t status;
  if (runtime == NULL || !valid_view_output(view) || required == NULL ||
      (frame == NULL && frame_capacity != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (!to_size(frame_capacity, &capacity))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = peek_queue(runtime->message_outbox, scratch, sizeof(scratch),
                      &frame_size);
  if (status != UIM_OK)
    return status;
  status = decode_frame(runtime, scratch, frame_size, &message);
  if (status != UIM_OK)
    return UIM_ERR_INTERNAL;
  if (capacity < frame_size) {
    *required = (uint64_t)frame_size;
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  }
  if (frame_size != 0U)
    memcpy(frame, scratch, frame_size);
  write_view(view, &message);
  *required = (uint64_t)frame_size;
  return UIM_OK;
}

uim_status_t uim_core_runtime_message_outbound_consume(
    uim_core_runtime_t *runtime, const uim_core_message_id_v1_t *id) {
  unsigned char scratch[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  decoded_message_t message;
  size_t frame_size = 0U;
  uim_status_t status;
  if (runtime == NULL || id == NULL || id->source_address == 0U ||
      id->session_generation == 0U || id->sequence == 0U ||
      id->reserved != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  status = peek_queue(runtime->message_outbox, scratch, sizeof(scratch),
                      &frame_size);
  if (status != UIM_OK)
    return status;
  status = decode_frame(runtime, scratch, frame_size, &message);
  if (status != UIM_OK)
    return UIM_ERR_INTERNAL;
  if (id->source_address != message.source ||
      id->session_generation != message.session || id->sequence != message.sequence)
    return UIM_ERR_INVALID_STATE;
  return pop_queue(runtime->message_outbox, scratch, sizeof(scratch), NULL);
}

static uim_status_t message_deliver_at_ns(
    uim_core_runtime_t *runtime, const void *frame, uint64_t frame_size,
    uint64_t now_ns) {
  decoded_message_t message;
  size_t size;
  uim_core_state_t state;
  uim_status_t status;
  uim_identity_message_info_t identity_message;
  uim_identity_acceptance_t identity_acceptance;
  int identity_hello = 0;
  int remote_handled = 0;
  int resource_handled = 0;
  if (runtime == NULL || frame == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (!to_size(frame_size, &size))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = decode_frame(runtime, frame, size, &message);
  if (status != UIM_OK)
    return status;
  if (message.destination != runtime->message_local_address &&
      message.destination != UIM_CORE_MESSAGE_BROADCAST_ADDRESS)
    return UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH;
  status = uim_core_get_state(runtime->core, &state);
  if (status != UIM_OK)
    return status;
  if (state != UIM_STATE_RUNNING || runtime->quiescing)
    return UIM_ERR_INVALID_STATE;
  if (runtime->identity != NULL) {
    if (message.type != UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1)
      return UIM_CORE_IDENTITY_ERR_AUTH_REQUIRED;
    status = uim_identity_verify(runtime->identity, message.source,
                                 message.destination, message.session,
                                 message.sequence,
                                 (const unsigned char *)frame +
                                     UIM_MESSAGE_FRAME_HEADER_SIZE,
                                 message.payload_size,
                                 runtime->message_local_address, now_ns,
                                 &identity_message, &identity_acceptance);
    if (status != UIM_OK) return status;
    identity_hello = identity_message.message_type ==
                     UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1;
    if (identity_hello) {
      uim_identity_commit(runtime->identity, &identity_acceptance);
      /* A newly authenticated direct neighbor can make bounded route work
         runnable even when no application frame will arrive afterward. */
      if (runtime->routing != NULL) {
        size_t work_used = 0U;
        int immediate = 0, deadline_valid = 0;
        uint64_t deadline = 0U;
        return uim_routing_poll(runtime, runtime->routing, now_ns, 1U,
            &work_used, &immediate, &deadline_valid, &deadline);
      }
      return UIM_OK;
    }
    if (identity_message.message_type ==
        UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1) {
      if (runtime->routing == NULL) return UIM_ERR_INVALID_STATE;
      status = uim_routing_handle(runtime, runtime->routing, &identity_message,
                                  message.source, now_ns);
      if (status == UIM_OK) {
        uim_identity_commit(runtime->identity, &identity_acceptance);
        size_t work_used = 0U;
        int immediate = 0, deadline_valid = 0;
        uint64_t deadline = 0U;
        status = uim_routing_poll(runtime, runtime->routing, now_ns, 1U,
            &work_used, &immediate, &deadline_valid, &deadline);
      }
      return status;
    }
    if (identity_message.message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_PROOF_INTERNAL)
      return UIM_ERR_INVALID_ARGUMENT;
    status = uim_resource_handle(runtime, runtime->resources, &identity_message,
        message.session, now_ns, &resource_handled);
    if (status != UIM_OK) return status;
    if (resource_handled) {
      uim_identity_commit(runtime->identity, &identity_acceptance);
      return UIM_OK;
    }
    if (runtime->remote_capabilities != NULL) {
      status = uim_remote_capability_handle(runtime,
          runtime->remote_capabilities, &identity_message, message.source,
          message.session, now_ns, &remote_handled);
      if (status != UIM_OK) return status;
      if (remote_handled) {
        uim_identity_commit(runtime->identity, &identity_acceptance);
        return UIM_OK;
      }
    }
  } else if (message.type == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
             message.type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 ||
             message.destination == UIM_CORE_MESSAGE_BROADCAST_ADDRESS) {
    return UIM_CORE_IDENTITY_ERR_AUTH_REQUIRED;
  }
  status = map_queue(uim_event_queue_push(runtime->message_inbox,
                                           message.type, frame, size));
  if (status == UIM_OK && runtime->identity != NULL)
    uim_identity_commit(runtime->identity, &identity_acceptance);
  return status;
}

uim_status_t uim_core_runtime_message_deliver_routed_frame(
    uim_core_runtime_t *runtime, const unsigned char *frame, size_t frame_size,
    uint64_t now_ns) {
  decoded_message_t message;
  uim_identity_message_info_t identity_message;
  uim_identity_message_info_t application_message;
  uim_identity_acceptance_t acceptance;
  uint8_t target_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t local_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  size_t payload_size;
  int remote_handled = 0;
  int resource_handled = 0;
  uim_status_t status;
  if (runtime == NULL || frame == NULL || runtime->routing == NULL ||
      runtime->identity == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  status = decode_frame(runtime, frame, frame_size, &message);
  if (status != UIM_OK) return status;
  if (message.destination != UIM_CORE_MESSAGE_LOGICAL_DESTINATION_V1 ||
      message.type != UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1)
    return UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH;
  payload_size = message.payload_size;
  status = uim_identity_verify_origin(runtime->identity, message.source,
      message.destination, message.session, message.sequence,
      frame + UIM_MESSAGE_FRAME_HEADER_SIZE, payload_size, now_ns,
      &identity_message, &acceptance);
  if (status != UIM_OK) return status;
  if (!uim_identity_local_device_id(runtime->identity, local_device_id))
    return UIM_ERR_INVALID_STATE;
  status = uim_routing_unwrap_application(&identity_message,
      target_device_id, &application_message);
  if (status != UIM_OK ||
      memcmp(target_device_id, local_device_id, sizeof(local_device_id)) != 0)
    return UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH;
  if (application_message.message_type ==
          UIM_CORE_MESSAGE_TYPE_ROUTE_TRANSIT_V1 ||
      application_message.message_type == UIM_CORE_MESSAGE_TYPE_ROUTE_PROOF_INTERNAL ||
      application_message.message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 ||
      application_message.message_type ==
          UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  status = uim_resource_handle(runtime, runtime->resources, &application_message,
      message.session, now_ns, &resource_handled);
  if (status != UIM_OK) return status;
  if (resource_handled) {
    uim_identity_commit(runtime->identity, &acceptance);
    return UIM_OK;
  }
  if (runtime->remote_capabilities != NULL) {
    status = uim_remote_capability_handle(runtime,
        runtime->remote_capabilities, &application_message, message.source,
        message.session, now_ns, &remote_handled);
    if (status != UIM_OK) return status;
    if (remote_handled) {
      uim_identity_commit(runtime->identity, &acceptance);
      return UIM_OK;
    }
  }
  status = map_queue(uim_event_queue_push(runtime->message_inbox,
      message.type, frame, frame_size));
  if (status == UIM_OK) uim_identity_commit(runtime->identity, &acceptance);
  return status;
}

uim_status_t uim_core_runtime_message_deliver(
    uim_core_runtime_t *runtime, const void *frame, uint64_t frame_size) {
  if (runtime == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (runtime->identity != NULL && !runtime->has_now)
    return UIM_ERR_INVALID_STATE;
  return message_deliver_at_ns(runtime, frame, frame_size, runtime->last_now);
}

uim_status_t uim_core_runtime_message_deliver_at(
    uim_core_runtime_t *runtime, const void *frame, uint64_t frame_size,
    const uim_time_point_v1_t *received_at) {
  if (runtime == NULL || received_at == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (received_at->struct_size != sizeof(*received_at) ||
      received_at->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(received_at->reserved, 2U) ||
      received_at->uncertainty_ns != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (received_at->time_domain_id != runtime->domain ||
      received_at->epoch_id != runtime->epoch)
    return UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH;
  return message_deliver_at_ns(runtime, frame, frame_size,
                               received_at->nanoseconds);
}

uim_status_t uim_core_runtime_message_receive(
    uim_core_runtime_t *runtime, uim_core_message_view_v1_t *view,
    void *payload, uint64_t payload_capacity, uint64_t *required) {
  unsigned char frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  decoded_message_t message;
  size_t capacity, frame_size = 0U, popped_size = 0U;
  uim_status_t status;
  if (runtime == NULL || !valid_view_output(view) || required == NULL ||
      (payload == NULL && payload_capacity != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (runtime->identity != NULL)
    return UIM_CORE_IDENTITY_ERR_AUTH_REQUIRED;
  if (!to_size(payload_capacity, &capacity))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = peek_queue(runtime->message_inbox, frame, sizeof(frame),
                      &frame_size);
  if (status != UIM_OK)
    return status;
  status = decode_frame(runtime, frame, frame_size, &message);
  if (status != UIM_OK)
    return UIM_ERR_INTERNAL;
  if (capacity < message.payload_size) {
    *required = (uint64_t)message.payload_size;
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  }
  status = pop_queue(runtime->message_inbox, frame, sizeof(frame), &popped_size);
  if (status != UIM_OK || popped_size != frame_size)
    return UIM_ERR_INTERNAL;
  if (message.payload_size != 0U)
    memcpy(payload, frame + UIM_MESSAGE_FRAME_HEADER_SIZE, message.payload_size);
  write_view(view, &message);
  *required = (uint64_t)message.payload_size;
  return UIM_OK;
}

static int valid_authenticated_view(
    const uim_core_authenticated_message_view_v1_t *view) {
  return view != NULL && view->struct_size == sizeof(*view) &&
         view->abi_version == UIM_CORE_IDENTITY_ABI_VERSION_1 &&
         view->flags == 0U && zeros64(view->reserved, 2U);
}

static void write_authenticated_view(
    uim_core_authenticated_message_view_v1_t *out,
    const decoded_message_t *message,
    const uim_identity_message_info_t *identity) {
  uim_core_authenticated_message_view_v1_t value;
  memset(&value, 0, sizeof(value));
  value.struct_size = sizeof(value);
  value.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  value.message_type = identity->message_type;
  memcpy(value.source_device_id, identity->source_device_id, 16U);
  value.source_address = message->source;
  value.destination_address = message->destination;
  value.session_generation = message->session;
  value.sequence = message->sequence;
  value.payload_size = (uint64_t)identity->payload_size;
  *out = value;
}

uim_status_t uim_core_runtime_authenticated_message_receive(
    uim_core_runtime_t *runtime,
    uim_core_authenticated_message_view_v1_t *view, void *payload,
    uint64_t payload_capacity, uint64_t *required) {
  unsigned char frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  decoded_message_t message;
  uim_identity_message_info_t identity;
  size_t capacity, frame_size = 0U, popped_size = 0U;
  uim_status_t status;
  if (runtime == NULL || !valid_authenticated_view(view) || required == NULL ||
      (payload == NULL && payload_capacity != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured || runtime->faulted ||
      runtime->identity == NULL)
    return UIM_CORE_IDENTITY_ERR_AUTH_REQUIRED;
  if (!to_size(payload_capacity, &capacity))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = peek_queue(runtime->message_inbox, frame, sizeof(frame),
                      &frame_size);
  if (status != UIM_OK) return status;
  status = decode_frame(runtime, frame, frame_size, &message);
  if (status != UIM_OK) return UIM_ERR_INTERNAL;
  if (message.type != UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1)
    return UIM_ERR_INTERNAL;
  status = uim_identity_unpack(frame + UIM_MESSAGE_FRAME_HEADER_SIZE,
                               message.payload_size, &identity);
  if (status != UIM_OK ||
      identity.message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1)
    return UIM_ERR_INTERNAL;
  if (identity.message_type == UIM_CORE_MESSAGE_TYPE_ROUTED_APPLICATION_V1) {
    uint8_t target_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
    uint8_t local_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
    uim_identity_message_info_t application;
    if (uim_routing_unwrap_application(&identity, target_device_id,
                                       &application) != UIM_OK ||
        !uim_identity_local_device_id(runtime->identity, local_device_id) ||
        memcmp(target_device_id, local_device_id, sizeof(local_device_id)) != 0)
      return UIM_ERR_INTERNAL;
    identity = application;
  }
  if (capacity < identity.payload_size) {
    *required = (uint64_t)identity.payload_size;
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  }
  status = pop_queue(runtime->message_inbox, frame, sizeof(frame), &popped_size);
  if (status != UIM_OK || popped_size != frame_size)
    return UIM_ERR_INTERNAL;
  if (identity.payload_size != 0U)
    memcpy(payload, identity.payload, identity.payload_size);
  write_authenticated_view(view, &message, &identity);
  *required = (uint64_t)identity.payload_size;
  return UIM_OK;
}

uim_status_t uim_core_runtime_message_preflight_close(
    const uim_core_runtime_t *runtime) {
  if (runtime == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured)
    return UIM_OK;
  if (uim_event_queue_preflight_close(runtime->message_outbox) !=
          UIM_EVENT_QUEUE_OK ||
      uim_event_queue_preflight_close(runtime->message_inbox) !=
          UIM_EVENT_QUEUE_OK)
    return UIM_ERR_BUSY;
  return UIM_OK;
}

uim_status_t uim_core_runtime_message_close(uim_core_runtime_t *runtime) {
  uim_status_t status;
  if (runtime == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!runtime->messaging_configured)
    return UIM_OK;
  status = uim_core_runtime_message_preflight_close(runtime);
  if (status != UIM_OK)
    return status;
  if (uim_event_queue_close(&runtime->message_inbox) != UIM_EVENT_QUEUE_OK)
    return UIM_ERR_INTERNAL;
  if (uim_event_queue_close(&runtime->message_outbox) != UIM_EVENT_QUEUE_OK)
    return UIM_ERR_INTERNAL;
  runtime->messaging_configured = 0U;
  runtime->message_local_address = 0U;
  runtime->message_session_generation = 0U;
  runtime->message_next_sequence = 0U;
  runtime->message_max_payload = 0U;
  return UIM_OK;
}
