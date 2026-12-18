#include "core_runtime_internal.h"
#include "memory_internal.h"
#include "task_manager_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static int zeros(const uint64_t *p, size_t n) {
  size_t i;
  for (i = 0U; i < n; ++i)
    if (p[i] != 0U)
      return 0;
  return 1;
}
static int to_size(uint64_t n, size_t *out) {
  if (n > (uint64_t)SIZE_MAX)
    return 0;
  *out = (size_t)n;
  return 1;
}
static uim_status_t map_event(uim_event_queue_status_t s) {
  switch (s) {
  case UIM_EVENT_QUEUE_OK:
    return UIM_OK;
  case UIM_EVENT_QUEUE_EMPTY:
    return UIM_CORE_RUNTIME_ERR_EMPTY;
  case UIM_EVENT_QUEUE_TOO_SMALL:
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  case UIM_EVENT_QUEUE_FULL:
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  case UIM_EVENT_QUEUE_EXHAUSTED:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_EVENT_QUEUE_OVERFLOW:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_EVENT_QUEUE_BUDGET_EXCEEDED:
    return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_EVENT_QUEUE_NO_MEMORY:
    return UIM_ERR_OUT_OF_MEMORY;
  case UIM_EVENT_QUEUE_INVALID:
    return UIM_ERR_INVALID_ARGUMENT;
  default:
    return UIM_ERR_INTERNAL;
  }
}
static uim_status_t map_operation(uim_operation_status_t s) {
  switch (s) {
  case UIM_OPERATION_OK:
    return UIM_OK;
  case UIM_OPERATION_EMPTY:
    return UIM_CORE_RUNTIME_ERR_EMPTY;
  case UIM_OPERATION_FULL:
  case UIM_OPERATION_COMPLETION_FULL:
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  case UIM_OPERATION_EXHAUSTED:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_OPERATION_TOO_LARGE:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_OPERATION_TOO_SMALL:
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  case UIM_OPERATION_BUDGET_EXCEEDED:
    return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_OPERATION_NO_MEMORY:
    return UIM_ERR_OUT_OF_MEMORY;
  case UIM_OPERATION_INVALID:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_OPERATION_INVALID_HANDLE:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_OPERATION_INVALID_CONFIG:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_OPERATION_OVERFLOW:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_OPERATION_BUSY:
    return UIM_ERR_BUSY;
  case UIM_OPERATION_INVALID_STATE:
  case UIM_OPERATION_DUPLICATE:
    return UIM_ERR_INVALID_STATE;
  default:
    return UIM_ERR_INTERNAL;
  }
}
static uim_status_t map_handle(uim_handle_status_t s) {
  switch (s) {
  case UIM_HANDLE_OK:
    return UIM_OK;
  case UIM_HANDLE_BUDGET_EXCEEDED:
    return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_HANDLE_NO_MEMORY:
    return UIM_ERR_OUT_OF_MEMORY;
  case UIM_HANDLE_FULL:
    return UIM_ERR_BUSY;
  case UIM_HANDLE_EXHAUSTED:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_HANDLE_OVERFLOW:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  default:
    return UIM_ERR_INTERNAL;
  }
}
static uim_status_t map_timer_open(uim_timer_status_t s) {
  switch (s) {
  case UIM_TIMER_OK:
    return UIM_OK;
  case UIM_TIMER_BUDGET_EXCEEDED:
    return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_TIMER_NO_MEMORY:
    return UIM_ERR_OUT_OF_MEMORY;
  case UIM_TIMER_OVERFLOW:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_TIMER_INVALID:
    return UIM_ERR_INVALID_ARGUMENT;
  default:
    return UIM_ERR_INTERNAL;
  }
}
static uim_status_t map_poll(uim_poll_status_t s) {
  switch (s) {
  case UIM_POLL_OK:
    return UIM_OK;
  case UIM_POLL_INVALID:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_POLL_OWNER_MISMATCH:
    return UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH;
  case UIM_POLL_CLOCK_REGRESSION:
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  case UIM_POLL_QUEUE_FULL:
    return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  case UIM_POLL_QUEUE_EXHAUSTED:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_POLL_CONFIG_MISMATCH:
    return UIM_CORE_RUNTIME_ERR_CONFIG_MISMATCH;
  case UIM_POLL_BUDGET_EXCEEDED:
    return UIM_ERR_BUDGET_EXCEEDED;
  default:
    return UIM_ERR_INTERNAL;
  }
}
static uim_operation_id_v1_t public_id(const uim_core_runtime_t *r,
                                       uim_operation_handle_t h) {
  uim_operation_id_v1_t id = {{0U, 0U}};
  (void)uim_operation_public_id(r->operations, h, &id.opaque[0], &id.opaque[1]);
  return id;
}
static int id_valid(const uim_operation_id_v1_t *id) {
  return id != NULL && (id->opaque[0] != 0U || id->opaque[1] != 0U);
}
uint32_t uim_core_runtime_abi_version(void) {
  return UIM_CORE_RUNTIME_ABI_VERSION_1;
}

uint32_t uim_provider_registry_abi_version(void) {
  return UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
}

uim_status_t uim_core_runtime_provider_registry_configure(
    uim_core_runtime_t *r, const uim_provider_registry_config_v1_t *c) {
  uim_core_state_t state;
  size_t capacity;
  uim_provider_registry_t *registry = NULL;
  uim_status_t s;
  if (r == NULL || c == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (c->struct_size != sizeof(*c) ||
      c->abi_version != UIM_PROVIDER_REGISTRY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(c->reserved, 2U) || c->capacity == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(c->capacity, &capacity)) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (r->faulted || r->providers != NULL) return UIM_ERR_INVALID_STATE;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK) return s;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  s = uim_provider_registry_open(r->core, capacity, &registry);
  if (s == UIM_OK) r->providers = registry;
  return s;
}

static uim_status_t runtime_registry_mutable(uim_core_runtime_t *r,
                                             int allow_stopped) {
  uim_core_state_t state;
  uim_status_t s;
  if (r == NULL || r->providers == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK) return s;
  if (state != UIM_STATE_READY && state != UIM_STATE_RUNNING &&
      state != UIM_STATE_QUIESCING && !(allow_stopped && state == UIM_STATE_STOPPED))
    return UIM_ERR_INVALID_STATE;
  return UIM_OK;
}

static int descriptor_valid_for_replace(uint64_t id,
    const uim_provider_descriptor_v1_t *d) {
  return d != NULL && d->logical_provider_id == id;
}

uim_status_t uim_core_runtime_provider_register(
    uim_core_runtime_t *r, const uim_provider_descriptor_v1_t *d) {
  uim_status_t s = runtime_registry_mutable(r, 0);
  uim_core_state_t state;
  if (s != UIM_OK) return s;
  if (uim_core_get_state(r->core, &state) != UIM_OK || state != UIM_STATE_READY)
    return UIM_ERR_INVALID_STATE;
  return uim_provider_registry_register(r->providers, d);
}

uim_status_t uim_core_runtime_provider_query(
    const uim_core_runtime_t *r, uint64_t id, uim_provider_view_v1_t *out) {
  uim_core_state_t state;
  if (r == NULL || r->providers == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted || uim_core_get_state(r->core, &state) != UIM_OK)
    return UIM_ERR_INVALID_STATE;
  return uim_provider_registry_query(r->providers, id, out);
}

uim_status_t uim_core_runtime_provider_replace(
    uim_core_runtime_t *r, uint64_t id,
    const uim_provider_descriptor_v1_t *d) {
  uim_provider_operation_refs_t refs;
  uim_status_t s = runtime_registry_mutable(r, 0);
  if (s != UIM_OK) return s;
  if (!descriptor_valid_for_replace(id, d)) return UIM_ERR_INVALID_ARGUMENT;
  if (uim_provider_source_preflight_close(r->sources) !=
      UIM_PROVIDER_SOURCE_OK) return UIM_ERR_BUSY;
  uim_operation_provider_refs(r->operations, id, &refs);
  if (refs.active != 0U || refs.request_pending != 0U ||
      refs.cancel_pending != 0U || refs.completion_pending != 0U ||
      refs.outcome_unknown != 0U) return UIM_ERR_BUSY;
  return uim_provider_registry_replace(r->providers, id, d);
}

uim_status_t uim_core_runtime_provider_unregister(uim_core_runtime_t *r,
                                                   uint64_t id) {
  uim_provider_operation_refs_t refs;
  uim_status_t s = runtime_registry_mutable(r, 1);
  if (s != UIM_OK) return s;
  if (uim_provider_source_preflight_close(r->sources) !=
      UIM_PROVIDER_SOURCE_OK) return UIM_ERR_BUSY;
  uim_operation_provider_refs(r->operations, id, &refs);
  if (refs.active != 0U || refs.request_pending != 0U ||
      refs.cancel_pending != 0U || refs.completion_pending != 0U ||
      refs.outcome_unknown != 0U) return UIM_ERR_BUSY;
  return uim_provider_registry_unregister(r->providers, id);
}

uim_status_t uim_core_runtime_provider_registry_close(uim_core_runtime_t *r) {
  uim_core_state_t state;
  uim_status_t s;
  if (r == NULL || r->providers == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK) return s;
  if (state != UIM_STATE_STOPPED) return UIM_ERR_INVALID_STATE;
  return uim_provider_registry_close(&r->providers);
}

uim_status_t uim_core_capability_registry_configure(
    uim_core_runtime_t *r, const uim_capability_registry_config_v1_t *c) {
  uim_core_state_t state;
  size_t capacity, parameter_budget;
  uim_capability_registry_t *registry = NULL;
  uim_status_t s;
  if (r == NULL || c == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (c->struct_size != sizeof(*c) ||
      c->abi_version != UIM_CAPABILITY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(c->reserved, 2U) || c->capacity == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(c->capacity, &capacity) ||
      !to_size(c->parameter_byte_budget, &parameter_budget))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (r->faulted || r->capabilities != NULL || r->providers == NULL)
    return UIM_ERR_INVALID_STATE;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK) return s;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  s = uim_capability_registry_open(r->core, r->handles, r->providers,
                                   capacity, parameter_budget, &registry);
  if (s == UIM_OK) r->capabilities = registry;
  return s;
}

uim_status_t uim_core_capability_create(
    uim_core_runtime_t *r, const uim_capability_descriptor_v1_t *d,
    uim_capability_id_v1_t *out) {
  uim_core_state_t state;
  uim_status_t s;
  if (r == NULL || d == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK) return s;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  return uim_capability_registry_create(r->capabilities, d, out);
}

uim_status_t uim_core_capability_query(
    const uim_core_runtime_t *r, const uim_capability_id_v1_t *id,
    uim_capability_view_v1_t *out) {
  if (r == NULL || id == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_capability_registry_query(r->capabilities, id, out);
}

uim_status_t uim_core_capability_count(
    const uim_core_runtime_t *r, uint64_t *out_count) {
  if (r == NULL || out_count == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (r->capabilities == NULL || r->faulted) return UIM_ERR_INVALID_STATE;
  *out_count = (uint64_t)uim_capability_registry_count(r->capabilities);
  return UIM_OK;
}

uim_status_t uim_core_capability_at(
    const uim_core_runtime_t *r, uint64_t index,
    uim_capability_id_v1_t *out_id, uim_capability_view_v1_t *out_view) {
  if (r == NULL || out_id == NULL || out_view == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->capabilities == NULL || r->faulted) return UIM_ERR_INVALID_STATE;
  if ((uint64_t)(size_t)index != index)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  return uim_capability_registry_at(r->capabilities, (size_t)index,
                                    out_id, out_view);
}

uim_status_t uim_core_capability_release(
    uim_core_runtime_t *r, const uim_capability_id_v1_t *id) {
  uim_core_state_t state;
  uim_capability_view_v1_t view = {0};
  uim_status_t s;
  if (r == NULL || id == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (r->capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK) return s;
  if (state != UIM_STATE_STOPPED) return UIM_ERR_INVALID_STATE;
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  s = uim_capability_registry_query(r->capabilities, id, &view);
  if (s != UIM_OK) return s;
  /* The approved release contract requires a Runtime-wide drain: Operation
     records do not carry Capability IDs, so Provider-local accounting cannot
     prove that unrelated UNKNOWN/completion state is absent. */
  if (uim_provider_source_preflight_close(r->sources) !=
          UIM_PROVIDER_SOURCE_OK ||
      uim_operation_manager_preflight_close(r->operations) != UIM_OPERATION_OK)
    return UIM_ERR_BUSY;
  return uim_capability_registry_release(r->capabilities, id);
}

uint32_t uim_core_task_abi_version(void) {
  return UIM_CORE_TASK_ABI_VERSION_1;
}

uim_status_t uim_core_runtime_task_manager_configure(
    uim_core_runtime_t *r, const uim_task_manager_config_v1_t *c) {
  uim_core_state_t state;
  uim_task_manager_t *manager = NULL;
  size_t capacity, max_description;
  uim_status_t status;
  if (r == NULL || c == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (c->struct_size != sizeof(*c) ||
      c->abi_version != UIM_CORE_TASK_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(c->reserved, 2U) || c->capacity == 0U ||
      c->max_description_bytes == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(c->capacity, &capacity) ||
      !to_size(c->max_description_bytes, &max_description))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (r->faulted || r->tasks != NULL || r->providers == NULL ||
      r->capabilities == NULL)
    return UIM_ERR_INVALID_STATE;
  if (max_description > r->max_request_bytes) return UIM_ERR_INVALID_ARGUMENT;
  status = uim_core_get_state(r->core, &state);
  if (status != UIM_OK) return status;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  status = uim_task_manager_open(r->core, r->handles, r->capabilities,
      r->operations, r->timers, r->events, capacity, max_description,
      r->max_timer_payload_bytes, r->domain, r->epoch, &manager);
  if (status == UIM_OK) r->tasks = manager;
  return status;
}

uim_status_t uim_core_task_submit(uim_core_runtime_t *r,
    const uim_task_descriptor_v1_t *descriptor, uim_task_id_v1_t *out_id) {
  uim_core_state_t state;
  if (r == NULL || r->tasks == NULL || descriptor == NULL || out_id == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted || r->quiescing || uim_core_get_state(r->core, &state) != UIM_OK ||
      state != UIM_STATE_RUNNING)
    return UIM_ERR_INVALID_STATE;
  return uim_task_submit(r->tasks, r, descriptor, out_id);
}

uim_status_t uim_core_task_query(const uim_core_runtime_t *r,
    const uim_task_id_v1_t *id, uim_task_view_v1_t *out) {
  if (r == NULL || r->tasks == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_task_query(r->tasks, id, out);
}

uim_status_t uim_core_task_description_read(const uim_core_runtime_t *r,
    const uim_task_id_v1_t *id, void *buffer, uint64_t capacity,
    uint64_t *required) {
  size_t cap, need = 0U;
  uim_status_t status;
  if (r == NULL || r->tasks == NULL || r->faulted || required == NULL ||
      (buffer == NULL && capacity != 0U)) return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(capacity, &cap)) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = uim_task_description_read(r->tasks, id, buffer, cap, &need);
  if (status == UIM_OK || status == UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL)
    *required = (uint64_t)need;
  return status;
}

uim_status_t uim_core_task_dispatch_local(uim_core_runtime_t *r,
    const uim_task_id_v1_t *id) {
  if (r == NULL || r->tasks == NULL || id == NULL || r->faulted ||
      r->quiescing) return UIM_ERR_INVALID_STATE;
  return uim_task_dispatch_local(r->tasks, r, id);
}

uim_status_t uim_core_task_assign_remote(uim_core_runtime_t *r,
    const uim_task_id_v1_t *id, const uim_time_point_v1_t *now,
    uim_task_assignment_v1_t *out) {
  if (r == NULL || r->tasks == NULL || id == NULL || now == NULL ||
      out == NULL || r->faulted || r->quiescing) return UIM_ERR_INVALID_STATE;
  return uim_task_assign_remote(r->tasks, r, id, now, out);
}

uim_status_t uim_core_task_assignment_query(const uim_core_runtime_t *r,
    const uim_task_id_v1_t *id, uim_task_assignment_v1_t *out) {
  if (r == NULL || r->tasks == NULL || id == NULL || out == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_task_assignment_query(r->tasks, id, out);
}

uim_status_t uim_core_task_cancel(uim_core_runtime_t *r,
    const uim_task_id_v1_t *id) {
  if (r == NULL || r->tasks == NULL || id == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_task_cancel(r->tasks, r, id);
}

uim_status_t uim_core_task_result_consume(uim_core_runtime_t *r,
    const uim_task_id_v1_t *id, void *result, uint64_t capacity,
    uint64_t *required) {
  uim_operation_id_v1_t operation_id;
  size_t local_capacity;
  size_t local_required = 0U;
  uim_status_t status;
  if (r == NULL || r->tasks == NULL || id == NULL || required == NULL ||
      (result == NULL && capacity != 0U)) return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(capacity, &local_capacity))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = uim_task_remote_result_consume(r->tasks, id, result, local_capacity,
                                           &local_required);
  if (status == UIM_OK || status == UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL) {
    *required = (uint64_t)local_required;
    return status;
  }
  if (status != UIM_CORE_RUNTIME_ERR_EMPTY) return status;
  status = uim_task_result_operation(r->tasks, id, &operation_id);
  if (status != UIM_OK) return status;
  return uim_core_runtime_completion_consume(r, &operation_id, result,
                                              capacity, required);
}

uim_status_t uim_core_task_release(uim_core_runtime_t *r,
    const uim_task_id_v1_t *id) {
  if (r == NULL || r->tasks == NULL || id == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_task_release(r->tasks, id);
}

uim_status_t uim_core_runtime_remote_capability_configure(
    uim_core_runtime_t *r, const uim_core_remote_capability_config_v1_t *c,
    const uim_core_remote_capability_peer_v1_t *allowed, uint64_t allowed_count) {
  uim_core_state_t state;
  size_t count;
  uim_status_t status;
  uim_remote_capability_manager_t *manager = NULL;
  if (r == NULL || c == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (allowed_count > SIZE_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  count = (size_t)allowed_count;
  if (r->faulted || r->remote_capabilities != NULL || r->identity == NULL ||
      !r->messaging_configured || r->capabilities == NULL || r->providers == NULL)
    return UIM_ERR_INVALID_STATE;
  status = uim_core_get_state(r->core, &state);
  if (status != UIM_OK) return status;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  status = uim_remote_capability_open(r, c, allowed, count, &manager);
  if (status == UIM_OK) r->remote_capabilities = manager;
  return status;
}

uim_status_t uim_core_runtime_remote_capability_query(
    uim_core_runtime_t *r, const uint8_t *peer, uint32_t cursor,
    const uim_time_point_v1_t *now, uint64_t *out_id) {
  if (r == NULL || r->remote_capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_remote_capability_query(r, r->remote_capabilities, peer, cursor,
                                      now, out_id);
}

uim_status_t uim_core_runtime_remote_capability_invoke(
    uim_core_runtime_t *r, const uim_remote_capability_reference_v1_t *ref,
    uint32_t operation_kind, const uim_time_point_v1_t *now,
    uint64_t *out_id) {
  if (r == NULL || r->remote_capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_remote_capability_invoke(r, r->remote_capabilities, ref,
                                      operation_kind, now, out_id);
}

uim_status_t uim_core_runtime_remote_capability_retry(
    uim_core_runtime_t *r, uint64_t request_id,
    const uim_time_point_v1_t *now) {
  if (r == NULL || r->remote_capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_remote_capability_retry(r, r->remote_capabilities, request_id, now);
}

uim_status_t uim_core_runtime_remote_capability_response_next(
    uim_core_runtime_t *r, uim_core_remote_capability_response_v1_t *out) {
  uim_status_t status;
  if (r == NULL || r->remote_capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  status = uim_remote_capability_response_next(r->remote_capabilities, out);
  if (status == UIM_OK && r->tasks != NULL)
    uim_task_remote_response_consumed(r->tasks, out);
  return status;
}

uim_status_t uim_core_runtime_remote_capability_cache_count(
    const uim_core_runtime_t *r, const uim_time_point_v1_t *now,
    uint64_t *out_count) {
  if (r == NULL || r->remote_capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_remote_capability_cache_count(r, r->remote_capabilities, now,
                                            out_count);
}

uim_status_t uim_core_runtime_remote_capability_cache_at(
    const uim_core_runtime_t *r, const uim_time_point_v1_t *now,
    uint64_t index, uim_core_remote_capability_cache_entry_v1_t *out_entry) {
  if (r == NULL || r->remote_capabilities == NULL || r->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_remote_capability_cache_at(r, r->remote_capabilities, now,
      index, out_entry);
}

uim_status_t uim_core_runtime_resource_snapshot(
    const uim_core_runtime_t *r, const uim_time_point_v1_t *now,
    uim_core_resource_snapshot_v1_t *out) {
  return uim_resource_snapshot(r, now, out);
}

uim_status_t uim_core_runtime_resource_configure(
    uim_core_runtime_t *r, const uim_core_resource_config_v1_t *c,
    const uim_core_resource_peer_v1_t *allowed, uint64_t allowed_count) {
  uim_core_state_t state;
  if (r == NULL || c == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (allowed_count > SIZE_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (r->faulted || r->resources != NULL || r->identity == NULL ||
      !r->messaging_configured || r->message_max_payload <
          UIM_CORE_RESOURCE_REQUIRED_MESSAGE_PAYLOAD_V1)
    return UIM_ERR_INVALID_STATE;
  if (uim_core_get_state(r->core, &state) != UIM_OK) return UIM_ERR_INTERNAL;
  if (state != UIM_STATE_READY) return UIM_ERR_INVALID_STATE;
  return uim_resource_open(r, c, allowed, (size_t)allowed_count, &r->resources);
}

uim_status_t uim_core_runtime_resource_query(
    uim_core_runtime_t *r, const uint8_t *peer,
    const uim_time_point_v1_t *now, uint64_t *out_id) {
  if (r == NULL || r->resources == NULL || r->faulted) return UIM_ERR_INVALID_STATE;
  return uim_resource_query(r, r->resources, peer, now, out_id);
}

uim_status_t uim_core_runtime_resource_response_next(
    uim_core_runtime_t *r, uim_core_resource_response_v1_t *out) {
  if (r == NULL || r->resources == NULL || r->faulted) return UIM_ERR_INVALID_STATE;
  return uim_resource_response_next(r->resources, out);
}

uim_status_t uim_core_runtime_resource_cache_count(
    const uim_core_runtime_t *r, const uim_time_point_v1_t *now, uint64_t *out) {
  if (r == NULL || r->resources == NULL || r->faulted) return UIM_ERR_INVALID_STATE;
  return uim_resource_cache_count(r, r->resources, now, out);
}

uim_status_t uim_core_runtime_resource_cache_at(
    const uim_core_runtime_t *r, const uim_time_point_v1_t *now,
    uint64_t index, uim_core_resource_cache_entry_v1_t *out) {
  if (r == NULL || r->resources == NULL || r->faulted) return UIM_ERR_INVALID_STATE;
  return uim_resource_cache_at(r, r->resources, now, index, out);
}

uim_status_t uim_core_runtime_open(uim_core_t *core,
                                   const uim_core_runtime_config_v1_t *c,
                                   uim_core_runtime_t **out) {
  uim_core_runtime_t *r;
  uim_core_state_t state;
  size_t ec, ep, tc, oc, cc, rq, rs, hc;
  uim_status_t st, rollback;
  if (core == NULL || c == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (*out != NULL)
    return UIM_ERR_OUTPUT_NOT_EMPTY;
  if (c->struct_size != sizeof(*c) ||
      c->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (c->flags != 0U || !zeros(c->reserved, 4U) || c->time_domain_id == 0U ||
      c->epoch_id == 0U || c->event_capacity == 0U || c->timer_capacity == 0U ||
      c->operation_capacity == 0U || c->completion_capacity == 0U ||
      c->max_event_payload_bytes < UIM_TIMER_EVENT_ENVELOPE_SIZE ||
      c->max_request_bytes == 0U || c->max_result_bytes == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(c->event_capacity, &ec) ||
      !to_size(c->max_event_payload_bytes, &ep) ||
      !to_size(c->timer_capacity, &tc) ||
      !to_size(c->operation_capacity, &oc) ||
      !to_size(c->completion_capacity, &cc) ||
      !to_size(c->max_request_bytes, &rq) ||
      !to_size(c->max_result_bytes, &rs) || tc > (SIZE_MAX - oc) / 2U)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  hc = oc + 2U * tc;
  st = uim_core_get_state(core, &state);
  if (st != UIM_OK)
    return st;
  if (state != UIM_STATE_READY)
    return UIM_ERR_INVALID_STATE;
  if (core->runtime != NULL)
    return UIM_ERR_BUSY;
  /* Allocate the control block from Core-owned storage so destroy preflight
     observes the runtime attachment in the same budget domain. */
  {
    uim_pool_t *p = NULL;
    void *storage = NULL;
    uim_pool_config_t cfg = {1U, sizeof(*r), _Alignof(max_align_t)};
    st = uim_pool_open(core, &cfg, &p);
    if (st != UIM_OK)
      return st;
    st = uim_pool_take(p, &storage);
    if (st != UIM_OK) {
      (void)uim_pool_close(&p);
      return st;
    }
    memset(storage, 0, sizeof(*r));
    r = storage;
    /* The runtime control object itself is owned by an otherwise empty pool. */
    r->core = core;
    r->domain = c->time_domain_id;
    r->epoch = c->epoch_id;
    r->max_request_bytes = rq;
    r->max_timer_payload_bytes = ep - UIM_TIMER_EVENT_ENVELOPE_SIZE;
    /* Keep its owner pool in the Runtime by storing it in a private sentinel
     * below. */
    r->control_pool = p;
  }
  st = map_handle(uim_handle_registry_open(core, hc, &r->handles));
  if (st != UIM_OK)
    goto fail;
  st = map_event(uim_event_queue_open(core, ec, ep, &r->events));
  if (st != UIM_OK)
    goto fail;
  st = map_timer_open(uim_timer_manager_open(core, r->handles, r->events, tc,
                                             ep - UIM_TIMER_EVENT_ENVELOPE_SIZE,
                                             &r->timers));
  if (st != UIM_OK)
    goto fail;
  st = map_operation(uim_operation_manager_open(core, r->handles, oc, cc, rq,
                                                rs, &r->operations));
  if (st != UIM_OK)
    goto fail;
  {
    uim_provider_source_status_t ss = uim_provider_source_open(
        core, r->handles, r->timers, r->events, r->operations, tc, rq, ep,
        r->domain, r->epoch, &r->sources);
    if (ss != UIM_PROVIDER_SOURCE_OK) {
      st = ss == UIM_PROVIDER_SOURCE_BUDGET      ? UIM_ERR_BUDGET_EXCEEDED
           : ss == UIM_PROVIDER_SOURCE_NO_MEMORY ? UIM_ERR_OUT_OF_MEMORY
           : ss == UIM_PROVIDER_SOURCE_EXHAUSTED
               ? UIM_CORE_RUNTIME_ERR_EXHAUSTED
           : ss == UIM_PROVIDER_SOURCE_BUSY ? UIM_ERR_BUSY
                                            : UIM_ERR_INTERNAL;
      goto fail;
    }
  }
  core->runtime = r;
  *out = r;
  return UIM_OK;
fail:
  rollback = UIM_OK;
  if (uim_provider_source_close(&r->sources) != UIM_PROVIDER_SOURCE_OK)
    rollback = UIM_ERR_INTERNAL;
  if (rollback == UIM_OK &&
      uim_operation_manager_close(&r->operations) != UIM_OPERATION_OK)
    rollback = UIM_ERR_INTERNAL;
  if (rollback == UIM_OK && uim_timer_manager_close(&r->timers) != UIM_TIMER_OK)
    rollback = UIM_ERR_INTERNAL;
  if (rollback == UIM_OK &&
      uim_event_queue_close(&r->events) != UIM_EVENT_QUEUE_OK)
    rollback = UIM_ERR_INTERNAL;
  if (rollback == UIM_OK &&
      uim_handle_registry_close(&r->handles) != UIM_HANDLE_OK)
    rollback = UIM_ERR_INTERNAL;
  if (rollback != UIM_OK) {
    r->faulted = 1U;
    core->runtime = r;
    *out = r;
    return UIM_ERR_INTERNAL;
  }
  {
    uim_pool_t *p = r->control_pool;
    void *obj = r;
    (void)uim_pool_release(p, &obj);
    (void)uim_pool_close(&p);
  }
  return st;
}

int uim_core_runtime_is_faulted(const uim_core_runtime_t *r) {
  return r != NULL && r->faulted != 0U;
}

uim_status_t uim_core_runtime_stop_preflight(const uim_core_runtime_t *r) {
  int events_pending = 0;
  if (r == NULL || r->faulted)
    return UIM_ERR_BUSY;
  if (!r->quiescing ||
      uim_provider_source_preflight_close(r->sources) !=
          UIM_PROVIDER_SOURCE_OK ||
      uim_core_runtime_message_preflight_close(r) != UIM_OK ||
      (r->routing != NULL &&
       uim_routing_preflight_close(r->routing) != UIM_OK) ||
      (r->remote_capabilities != NULL &&
       uim_remote_capability_preflight_close(r->remote_capabilities) != UIM_OK) ||
      uim_timer_manager_preflight_close(r->timers) != UIM_TIMER_OK ||
      uim_operation_manager_preflight_close(r->operations) !=
          UIM_OPERATION_OK ||
      !uim_event_queue_has_items(r->events, &events_pending) || events_pending)
    return UIM_ERR_BUSY;
  return UIM_OK;
}

uim_status_t uim_core_runtime_poll(uim_core_runtime_t *r,
                                   const uim_time_point_v1_t *now,
                                   uint64_t budget,
                                   uim_core_poll_result_v1_t *out) {
  uim_core_state_t state;
  uim_poll_result_t pr;
  uim_status_t s;
  uim_poll_status_t ps;
  uim_core_poll_result_v1_t value;
  if (r == NULL || now == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if ((out->flags & ~UINT32_C(3)) != 0U || !zeros(out->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (out->next_wake.struct_size != sizeof(out->next_wake) ||
      out->next_wake.abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(out->next_wake.reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (now->struct_size != sizeof(*now) ||
      now->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(now->reserved, 2U) || now->uncertainty_ns != 0U || budget == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted || r->core == NULL)
    return UIM_ERR_INVALID_STATE;
  if (now->time_domain_id != r->domain || now->epoch_id != r->epoch)
    return UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH;
  if (r->has_now && now->nanoseconds < r->last_now)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  if (budget > SIZE_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  s = uim_core_get_state(r->core, &state);
  if (s != UIM_OK)
    return s;
  if (state != UIM_STATE_RUNNING)
    return UIM_ERR_INVALID_STATE;
  ps = uim_core_poll_step_with_sources(
      r->core, r->timers, r->operations, r->sources, r->tasks, r->events,
      now->nanoseconds,
      (size_t)budget, &r->submit_sequence, r->quiescing == 0U, &pr);
  r->last_now = now->nanoseconds;
  r->has_now = 1U;
  if (r->remote_capabilities != NULL) {
    s = uim_remote_capability_poll(r, r->remote_capabilities, now->nanoseconds);
    if (s != UIM_OK) return s;
    {
      uint64_t remote_deadline = 0U;
      if (uim_remote_capability_next_deadline(r->remote_capabilities,
                                               &remote_deadline)) {
        if (remote_deadline <= now->nanoseconds) {
          pr.immediate_work = 1;
        } else if (!pr.next_wake_valid || remote_deadline < pr.next_wake_ns) {
          pr.next_wake_valid = 1;
          pr.next_wake_ns = remote_deadline;
        }
      }
    }
  }
  if (r->resources != NULL) {
    s = uim_resource_poll(r->resources, now->nanoseconds);
    if (s != UIM_OK) return s;
    {
      uint64_t deadline = 0U;
      if (uim_resource_next_deadline(r->resources, &deadline)) {
        if (deadline <= now->nanoseconds) pr.immediate_work = 1;
        else if (!pr.next_wake_valid || deadline < pr.next_wake_ns) {
          pr.next_wake_valid = 1; pr.next_wake_ns = deadline;
        }
      }
    }
  }
  if (r->routing != NULL) {
    size_t route_work_used = 0U;
    const size_t route_budget = pr.work_used < (size_t)budget
        ? (size_t)budget - pr.work_used : 0U;
    int route_immediate = 0, route_deadline_valid = 0;
    uint64_t route_deadline = 0U;
    s = uim_routing_poll(r, r->routing, now->nanoseconds, route_budget,
        &route_work_used, &route_immediate, &route_deadline_valid,
        &route_deadline);
    if (s != UIM_OK) return s;
    pr.immediate_work = pr.immediate_work || route_immediate;
    if (route_deadline_valid &&
        (!pr.next_wake_valid || route_deadline < pr.next_wake_ns)) {
      pr.next_wake_valid = 1;
      pr.next_wake_ns = route_deadline;
    }
  }
  memset(&value, 0, sizeof(value));
  value.struct_size = sizeof(value);
  value.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  value.status = map_poll(ps);
  value.next_wake.struct_size = sizeof(value.next_wake);
  value.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  value.timers_enqueued = pr.timers_enqueued;
  if (pr.immediate_work)
    value.flags |= UIM_CORE_POLL_IMMEDIATE_WORK;
  if (pr.next_wake_valid) {
    value.flags |= UIM_CORE_POLL_NEXT_WAKE_VALID;
    value.next_wake.time_domain_id = r->domain;
    value.next_wake.epoch_id = r->epoch;
    value.next_wake.nanoseconds = pr.next_wake_ns;
  }
  *out = value;
  return value.status;
}

uim_status_t uim_core_runtime_event_pop(uim_core_runtime_t *r,
                                        uim_event_view_v1_t *view,
                                        void *payload, uint64_t cap,
                                        uint64_t *required) {
  uim_event_view_t iv;
  size_t sc, sr;
  uim_event_queue_status_t qs;
  uim_status_t st;
  uim_event_view_v1_t v;
  if (r == NULL || view == NULL || required == NULL ||
      (payload == NULL && cap != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (view->struct_size != sizeof(*view) ||
      view->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(view->reserved, 2U) || view->flags != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(cap, &sc))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  {
    int has_items = 0;
    if (uim_event_queue_has_items(r->events, &has_items) == 0)
      return UIM_ERR_INTERNAL;
    if (!has_items)
      return UIM_CORE_RUNTIME_ERR_EMPTY;
  }
  {
    uim_event_view_t head;
    size_t need = 0U;
    unsigned char internal_payload[64];
    uim_event_queue_status_t peek = uim_event_queue_peek(
        r->events, &head, internal_payload, sizeof(internal_payload), &need);
    if (peek != UIM_EVENT_QUEUE_OK)
      return map_event(peek);
    if (uim_provider_source_event_is_internal(r->sources, &head))
      return UIM_ERR_INVALID_STATE;
  }
  /* Probe with zero capacity first; this preserves the queue and reports size.
   */
  qs = uim_event_queue_pop(r->events, &iv, payload, sc, &sr);
  if (qs == UIM_EVENT_QUEUE_EMPTY)
    return UIM_CORE_RUNTIME_ERR_EMPTY;
  if (qs == UIM_EVENT_QUEUE_TOO_SMALL) {
    *required = sr;
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  }
  st = map_event(qs);
  if (st != UIM_OK)
    return st;
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v);
  v.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  v.type = iv.type;
  v.sequence = iv.sequence;
  v.payload_size = iv.payload_size;
  *view = v;
  *required = iv.payload_size;
  return UIM_OK;
}

uim_status_t uim_core_runtime_operation_submit(uim_core_runtime_t *r,
                                               uint64_t provider, uint32_t kind,
                                               const void *request,
                                               uint64_t size,
                                               uim_operation_id_v1_t *out) {
  size_t n;
  uim_operation_handle_t h;
  uim_status_t st;
  uim_core_state_t state;
  if (r == NULL || out == NULL || provider == 0U ||
      (size != 0U && request == NULL))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(size, &n))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (r->faulted || r->quiescing)
    return UIM_ERR_INVALID_STATE;
  if (r->submit_sequence == UINT64_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (uim_core_get_state(r->core, &state) != UIM_OK ||
      state != UIM_STATE_RUNNING)
    return UIM_ERR_INVALID_STATE;
  /* An unconfigured Runtime retains the historical explicit-provider mode. */
  if (r->providers != NULL &&
      !uim_provider_registry_supports(r->providers, provider, kind))
    return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  st = map_operation(uim_operation_submit_provider(
      r->operations, provider, kind, r->submit_sequence + 1U, request, n, &h));
  if (st == UIM_OK)
    r->submit_sequence++;
  if (st == UIM_OK)
    *out = public_id(r, h);
  return st;
}

uim_status_t uim_core_runtime_provider_request_next(
    uim_core_runtime_t *r, uim_provider_request_v1_t *view, void *request,
    uint64_t cap, uint64_t *required) {
  uim_operation_handle_t h;
  uint64_t provider, seq;
  uint32_t kind;
  size_t sz, sc, req;
  uim_status_t st;
  uim_provider_request_v1_t v;
  if (r == NULL || view == NULL || required == NULL ||
      (request == NULL && cap != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (view->struct_size != sizeof(*view) ||
      view->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(view->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!to_size(cap, &sc))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  st = map_operation(uim_operation_next_provider_request(
      r->operations, &r->request_cursor, &h, &provider, &seq, &kind, &sz,
      request, sc, &req));
  if (st != UIM_OK) {
    if (st == UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL)
      *required = req;
    return st;
  }
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v);
  v.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  v.command = UIM_PROVIDER_COMMAND_REQUEST;
  v.operation_kind = kind;
  v.provider_id = provider;
  v.sequence = seq;
  v.request_size = sz;
  v.operation_id = public_id(r, h);
  *view = v;
  *required = sz;
  return UIM_OK;
}

static uim_status_t decode_id(uim_core_runtime_t *r,
                              const uim_operation_id_v1_t *id,
                              uim_operation_handle_t *h) {
  uint64_t p, s;
  uint32_t k;
  size_t rq, rs;
  uim_operation_state_t state;
  if (!id_valid(id))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!uim_operation_handle_from_public_id(r->operations, id->opaque[0],
                                           id->opaque[1], h) ||
      !uim_operation_lookup_id(r->operations, *h, &p, &s, &k, &rq, &rs, &state))
    return UIM_ERR_INVALID_ARGUMENT;
  return UIM_OK;
}
uim_status_t uim_core_runtime_provider_respond(uim_core_runtime_t *r,
                                               const uim_operation_id_v1_t *id,
                                               uint32_t outcome, uint32_t code,
                                               const void *result,
                                               uint64_t size) {
  size_t n;
  uim_operation_handle_t h;
  uim_operation_result_kind_t k;
  uim_status_t st;
  if (r == NULL || (size != 0U && result == NULL))
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (!to_size(size, &n))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  st = decode_id(r, id, &h);
  if (st != UIM_OK)
    return st;
  {
    uint64_t p, q;
    uint32_t kind;
    size_t rq, rs;
    uim_operation_state_t state;
    (void)uim_operation_lookup_id(r->operations, h, &p, &q, &kind, &rq, &rs,
                                  &state);
    if (state == UIM_OPERATION_ACCEPTED)
      return UIM_ERR_INVALID_STATE;
  }
  if (outcome == UIM_PROVIDER_OUTCOME_SUCCESS)
    k = UIM_OPERATION_RESULT_SUCCESS;
  else if (outcome == UIM_PROVIDER_OUTCOME_FAILURE)
    k = UIM_OPERATION_RESULT_FAILURE;
  else if (outcome == UIM_PROVIDER_OUTCOME_CANCELLED)
    k = UIM_OPERATION_RESULT_CANCELLED;
  else
    return UIM_ERR_INVALID_ARGUMENT;
  return map_operation(
      uim_operation_complete(r->operations, h, k, code, result, n));
}
uim_status_t uim_core_runtime_operation_mark_unknown(
    uim_core_runtime_t *r, const uim_operation_id_v1_t *id, uint32_t reason) {
  if (r == NULL || id == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  uim_operation_handle_t h;
  uim_status_t s = decode_id(r, id, &h);
  if (s != UIM_OK)
    return s;
  return map_operation(uim_operation_mark_unknown(r->operations, h, reason));
}
static uint32_t state_public(uim_operation_state_t s) {
  switch (s) {
  case UIM_OPERATION_ACCEPTED:
    return UIM_OPERATION_STATE_ACCEPTED;
  case UIM_OPERATION_RUNNING:
    return UIM_OPERATION_STATE_RUNNING;
  case UIM_OPERATION_CANCEL_REQUESTED:
    return UIM_OPERATION_STATE_CANCEL_REQUESTED;
  case UIM_OPERATION_OUTCOME_UNKNOWN:
    return UIM_OPERATION_STATE_OUTCOME_UNKNOWN;
  case UIM_OPERATION_COMPLETED:
    return UIM_OPERATION_STATE_SUCCEEDED;
  case UIM_OPERATION_FAILED:
    return UIM_OPERATION_STATE_FAILED;
  default:
    return UIM_OPERATION_STATE_CANCELLED;
  }
}
uim_status_t uim_core_runtime_operation_status(const uim_core_runtime_t *r,
                                               const uim_operation_id_v1_t *id,
                                               uim_operation_view_v1_t *out) {
  uim_operation_handle_t h;
  uint64_t p, q;
  uint32_t k;
  size_t rq, rs;
  uim_operation_state_t s;
  uim_operation_view_v1_t v;
  if (r == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out->reserved0 != 0U || !zeros(out->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!id_valid(id) || !uim_operation_handle_from_public_id(
                           r->operations, id->opaque[0], id->opaque[1], &h))
    return UIM_ERR_INVALID_ARGUMENT;
  if (!uim_operation_lookup_id(r->operations, h, &p, &q, &k, &rq, &rs, &s))
    return UIM_ERR_INVALID_ARGUMENT;
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v);
  v.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  v.state = state_public(s);
  v.provider_id = p;
  v.sequence = q;
  v.request_size = rq;
  v.result_size = rs;
  *out = v;
  return UIM_OK;
}
uim_status_t
uim_core_runtime_operation_cancel(uim_core_runtime_t *r,
                                  const uim_operation_id_v1_t *id) {
  if (r == NULL || id == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  uim_operation_handle_t h;
  uim_status_t s = decode_id(r, id, &h);
  if (s != UIM_OK)
    return s;
  {
    uim_operation_status_t os = uim_operation_cancel_request(r->operations, h);
    if (os == UIM_OPERATION_DUPLICATE)
      return UIM_OK;
    return map_operation(os);
  }
}
uim_status_t
uim_core_runtime_provider_cancel_next(uim_core_runtime_t *r,
                                      uim_provider_cancel_v1_t *out) {
  uim_operation_handle_t h;
  uint64_t p, q;
  uint32_t k;
  uim_provider_cancel_v1_t v;
  uim_status_t s;
  if (r == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(out->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  s = map_operation(uim_operation_provider_cancel_next(
      r->operations, &r->cancel_cursor, &h, &p, &q, &k));
  if (s != UIM_OK)
    return s;
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v);
  v.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  v.command = UIM_PROVIDER_COMMAND_CANCEL;
  v.operation_kind = k;
  v.provider_id = p;
  v.sequence = q;
  v.operation_id = public_id(r, h);
  *out = v;
  return UIM_OK;
}
uim_status_t uim_core_runtime_completion_peek(const uim_core_runtime_t *r,
                                              uim_completion_view_v1_t *out) {
  uim_operation_handle_t h;
  uim_operation_state_t state;
  uint64_t seq;
  uint64_t p, q;
  uint32_t k;
  size_t rq, rs;
  uim_operation_status_t os;
  uim_completion_view_v1_t v;
  if (r == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(out->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  os = uim_operation_next_completion(r->operations, &h, &state, &seq);
  if (os != UIM_OPERATION_OK)
    return map_operation(os);
  (void)uim_operation_lookup_id(r->operations, h, &p, &q, &k, &rq, &rs, &state);
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v);
  v.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  v.terminal_state = state_public(state);
  v.id = public_id(r, h);
  v.completion_sequence = seq;
  v.result_size = rs;
  (void)uim_operation_result_code(r->operations, h, &v.result_code);
  *out = v;
  return UIM_OK;
}
uim_status_t uim_core_runtime_completion_consume(
    uim_core_runtime_t *r, const uim_operation_id_v1_t *id, void *result,
    uint64_t cap, uint64_t *required) {
  uim_operation_handle_t h, front;
  uim_operation_state_t state;
  uint64_t seq;
  size_t sc, sr;
  uim_status_t s;
  uim_operation_status_t os;
  if (r == NULL || required == NULL || (result == NULL && cap != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (!to_size(cap, &sc))
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  s = decode_id(r, id, &h);
  if (s != UIM_OK)
    return s;
  os = uim_operation_next_completion(r->operations, &front, &state, &seq);
  if (os != UIM_OPERATION_OK)
    return map_operation(os);
  {
    uim_operation_id_v1_t front_id = public_id(r, front);
    if (front_id.opaque[0] != id->opaque[0] ||
        front_id.opaque[1] != id->opaque[1])
      return UIM_ERR_INVALID_STATE;
  }
  os = uim_operation_consume_completion(r->operations, h, result, sc, &sr);
  if (os == UIM_OPERATION_TOO_SMALL) {
    *required = sr;
    return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  }
  if (os != UIM_OPERATION_OK)
    return map_operation(os);
  *required = sr;
  uim_provider_source_completion_consumed(r->sources, h, state_public(state),
                                          r->has_now ? r->last_now : 0U);
  if (r->tasks != NULL)
    uim_task_completion_consumed(r->tasks, id, state_public(state));
  return UIM_OK;
}
uim_status_t uim_core_runtime_quiesce(uim_core_runtime_t *r) {
  if (r == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (r->remote_capabilities != NULL) {
    const uim_status_t status =
        uim_remote_capability_quiesce(r->remote_capabilities);
    if (status != UIM_OK) return status;
  }
  if (r->resources != NULL) {
    const uim_status_t status = uim_resource_quiesce(r, r->resources);
    if (status != UIM_OK) return status;
  }
  r->quiescing = 1U;
  return UIM_OK;
}
uim_status_t uim_core_runtime_cancel_timers(uim_core_runtime_t *r,
                                            uint64_t *out) {
  size_t count = 0U;
  uim_timer_status_t status;
  if (r == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!r->quiescing || r->faulted)
    return UIM_ERR_INVALID_STATE;
  if (uim_provider_source_has_armed(r->sources))
    return UIM_ERR_BUSY;
  status = uim_timer_cancel_all(r->timers, &count);
  if (status == UIM_TIMER_OK) {
    uim_task_timers_cancelled(r->tasks);
    *out = (uint64_t)count;
    return UIM_OK;
  }
  return status == UIM_TIMER_BUSY ? UIM_ERR_BUSY : UIM_ERR_INTERNAL;
}
uim_status_t uim_core_runtime_close_preflight(uim_core_runtime_t *r) {
  uim_core_state_t state;
  if (r == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (!r->quiescing)
    return UIM_ERR_BUSY;
  if (r->providers != NULL)
    return UIM_ERR_BUSY;
  if (uim_core_get_state(r->core, &state) != UIM_OK)
    return UIM_ERR_INTERNAL;
  if ((state != UIM_STATE_READY && state != UIM_STATE_STOPPED) ||
      (r->capabilities != NULL &&
       (state != UIM_STATE_STOPPED ||
        uim_capability_registry_preflight_close(r->capabilities) != UIM_OK)) ||
      uim_provider_source_preflight_close(r->sources) !=
          UIM_PROVIDER_SOURCE_OK ||
      uim_core_runtime_message_preflight_close(r) != UIM_OK ||
      (r->routing != NULL &&
       uim_routing_preflight_close(r->routing) != UIM_OK) ||
      (r->remote_capabilities != NULL &&
       uim_remote_capability_preflight_close(r->remote_capabilities) != UIM_OK) ||
      (r->resources != NULL &&
       uim_resource_preflight_close(r->resources) != UIM_OK) ||
      (r->tasks != NULL &&
       uim_task_manager_preflight_close(r->tasks) != UIM_OK) ||
      uim_timer_manager_preflight_close(r->timers) != UIM_TIMER_OK ||
      uim_operation_manager_preflight_close(r->operations) !=
          UIM_OPERATION_OK ||
      uim_event_queue_preflight_close(r->events) != UIM_EVENT_QUEUE_OK)
    return UIM_ERR_BUSY;
  return UIM_OK;
}
uim_status_t uim_core_runtime_close(uim_core_runtime_t **inout) {
  uim_core_runtime_t *r;
  uim_status_t s;
  uim_pool_t *pool;
  void *obj;
  if (inout == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  r = *inout;
  if (r == NULL)
    return UIM_OK;
  if (r->providers != NULL)
    return UIM_ERR_BUSY;
  if (r->capabilities != NULL) {
    uim_core_state_t state;
    if (uim_core_get_state(r->core, &state) != UIM_OK)
      return UIM_ERR_INTERNAL;
    if (state != UIM_STATE_STOPPED ||
        uim_capability_registry_preflight_close(r->capabilities) != UIM_OK)
      return UIM_ERR_BUSY;
  }
  if (!r->faulted) {
    s = uim_core_runtime_close_preflight(r);
    if (s != UIM_OK)
      return s;
  }
  if (r->remote_capabilities != NULL &&
      uim_remote_capability_close(&r->remote_capabilities) != UIM_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (r->resources != NULL && uim_resource_close(&r->resources) != UIM_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  s = uim_routing_close(&r->routing);
  if (s != UIM_OK) return s;
  if (uim_core_runtime_message_close(r) != UIM_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (uim_identity_close(&r->identity) != UIM_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (r->capabilities != NULL) {
    if (uim_capability_registry_close(&r->capabilities) != UIM_OK) {
      r->faulted = 1U;
      return UIM_ERR_INTERNAL;
    }
  }
  if (uim_provider_source_close(&r->sources) != UIM_PROVIDER_SOURCE_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (uim_task_manager_close(&r->tasks) != UIM_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (uim_operation_manager_close(&r->operations) != UIM_OPERATION_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (uim_timer_manager_close(&r->timers) != UIM_TIMER_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (uim_event_queue_close(&r->events) != UIM_EVENT_QUEUE_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  if (uim_handle_registry_close(&r->handles) != UIM_HANDLE_OK) {
    r->faulted = 1U;
    return UIM_ERR_INTERNAL;
  }
  r->core->runtime = NULL;
  pool = r->control_pool;
  obj = r;
  s = uim_pool_release(pool, &obj);
  if (s != UIM_OK)
    return UIM_ERR_INTERNAL;
  *inout = NULL;
  return uim_pool_close(&pool);
}

static uim_status_t map_source(uim_provider_source_status_t s) {
  switch (s) {
  case UIM_PROVIDER_SOURCE_OK:
    return UIM_OK;
  case UIM_PROVIDER_SOURCE_INVALID:
    return UIM_ERR_INVALID_ARGUMENT;
  case UIM_PROVIDER_SOURCE_BUSY:
    return UIM_ERR_BUSY;
  case UIM_PROVIDER_SOURCE_EXHAUSTED:
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_PROVIDER_SOURCE_BUDGET:
    return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_PROVIDER_SOURCE_NO_MEMORY:
    return UIM_ERR_OUT_OF_MEMORY;
  case UIM_PROVIDER_SOURCE_CONFIG_MISMATCH:
    return UIM_CORE_RUNTIME_ERR_CONFIG_MISMATCH;
  case UIM_PROVIDER_SOURCE_ABI_MISMATCH:
    return UIM_ERR_ABI_MISMATCH;
  default:
    return UIM_ERR_INTERNAL;
  }
}

uim_status_t
uim_core_runtime_periodic_source_start(uim_core_runtime_t *r,
                                       const uim_periodic_source_config_v1_t *c,
                                       uim_periodic_source_id_v1_t *out) {
  uim_core_state_t state;
  if (r == NULL || c == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted || r->quiescing)
    return UIM_ERR_INVALID_STATE;
  if (c->struct_size != sizeof(*c) ||
      c->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1 ||
      c->first_deadline.struct_size != sizeof(c->first_deadline) ||
      c->first_deadline.abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (c->first_deadline.time_domain_id != r->domain ||
      c->first_deadline.epoch_id != r->epoch)
    return UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH;
  if (uim_core_get_state(r->core, &state) != UIM_OK ||
      state != UIM_STATE_RUNNING)
    return UIM_ERR_INVALID_STATE;
  if (r->providers != NULL &&
      !uim_provider_registry_supports(r->providers, c->provider_id,
                                      c->operation_kind))
    return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  {
    uim_provider_source_status_t ss = uim_provider_source_start(
        r->sources, c, 1, r->has_now != 0U, r->last_now, out);
    if (uim_provider_source_is_faulted(r->sources))
      r->faulted = 1U;
    return map_source(ss);
  }
}

uim_status_t
uim_core_runtime_periodic_source_stop(uim_core_runtime_t *r,
                                      const uim_periodic_source_id_v1_t *id) {
  if (r == NULL || id == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  return map_source(uim_provider_source_stop(r->sources, id));
}

uim_status_t
uim_core_runtime_periodic_source_status(const uim_core_runtime_t *r,
                                        const uim_periodic_source_id_v1_t *id,
                                        uim_periodic_source_view_v1_t *out) {
  if (r == NULL || id == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  return map_source(uim_provider_source_status(r->sources, id, out));
}

uim_status_t uim_core_runtime_periodic_source_release(
    uim_core_runtime_t *r, const uim_periodic_source_id_v1_t *id) {
  if (r == NULL || id == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->faulted)
    return UIM_ERR_INVALID_STATE;
  return map_source(uim_provider_source_release(r->sources, id));
}
