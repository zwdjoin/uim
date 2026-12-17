#ifndef UIM_CORE_RUNTIME_INTERNAL_H
#define UIM_CORE_RUNTIME_INTERNAL_H

#include "device_internal.h"
#include "capability_registry_internal.h"
#include "event_queue_internal.h"
#include "handle_internal.h"
#include "identity_internal.h"
#include "memory_internal.h"
#include "operation_internal.h"
#include "poll_internal.h"
#include "provider_source_internal.h"
#include "provider_registry_internal.h"
#include "remote_capability_internal.h"
#include "resource_internal.h"
#include "routing_internal.h"
#include "timer_internal.h"
#include "task_manager_internal.h"
#include "uim/core_runtime.h"

struct uim_core_runtime {
  uim_pool_t *control_pool;
  uim_core_t *core;
  uim_handle_registry_t *handles;
  uim_event_queue_t *events;
  uim_timer_manager_t *timers;
  uim_operation_manager_t *operations;
  uim_provider_registry_t *providers;
  uim_capability_registry_t *capabilities;
  uim_provider_source_manager_t *sources;
  uim_event_queue_t *message_outbox, *message_inbox;
  uim_core_identity_manager_t *identity;
  uim_remote_capability_manager_t *remote_capabilities;
  uim_resource_manager_t *resources;
  uim_core_routing_manager_t *routing;
  uim_task_manager_t *tasks;
  uint64_t domain, epoch, last_now, request_cursor, submit_sequence,
      cancel_cursor, message_local_address, message_session_generation,
      message_next_sequence;
  size_t message_max_payload;
  size_t max_request_bytes;
  size_t max_timer_payload_bytes;
  unsigned char has_now, quiescing, faulted, messaging_configured,
      message_sequence_exhausted;
};

uim_status_t uim_core_runtime_close_preflight(uim_core_runtime_t *);
int uim_core_runtime_is_faulted(const uim_core_runtime_t *);
uim_status_t uim_core_runtime_stop_preflight(const uim_core_runtime_t *);
uim_status_t uim_core_runtime_message_preflight_close(
    const uim_core_runtime_t *);
uim_status_t uim_core_runtime_message_close(uim_core_runtime_t *);
uim_status_t uim_core_runtime_message_send_routing_protocol(
    uim_core_runtime_t *, uint64_t, const void *, uint64_t,
    uim_core_message_id_v1_t *);
uim_status_t uim_core_runtime_message_send_direct(
    uim_core_runtime_t *, uint64_t, uint32_t, const void *, uint64_t,
    uim_core_message_id_v1_t *);
uim_status_t uim_core_runtime_message_sign_frame(
    uim_core_runtime_t *, uint64_t, uint32_t, const void *, size_t,
    unsigned char *, size_t, size_t *, uim_core_message_id_v1_t *);
uim_status_t uim_core_runtime_message_deliver_routed_frame(
    uim_core_runtime_t *, const unsigned char *, size_t, uint64_t now_ns);

#endif
