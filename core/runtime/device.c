#include "core_runtime_internal.h"
#include "device_internal.h"
#include "memory_internal.h"

#include <stdint.h>
#include <string.h>

static int uim_reserved_is_zero(const uint64_t reserved[2]) {
  return reserved[0] == UINT64_C(0) && reserved[1] == UINT64_C(0);
}

static int uim_state_is_live(uim_core_state_t state) {
  return state <= UIM_STATE_FAILED;
}

static int uim_size_to_u64(size_t size, uint64_t *out) {
  uintmax_t wide = (uintmax_t)size;
  if (wide > (uintmax_t)UINT64_MAX) {
    return 0;
  }
  *out = (uint64_t)wide;
  return 1;
}

uint32_t uim_core_abi_version(void) { return UIM_ABI_VERSION_1; }

uim_status_t uim_core_create(const uim_core_config_v1_t *config,
                             const uim_allocator_v1_t *allocator,
                             uim_core_t **out_core) {
  uim_core_t *core;
  size_t size = sizeof(uim_core_t);
  size_t alignment = _Alignof(uim_core_t);
  uint64_t required;

  if (out_core == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (*out_core != NULL) {
    return UIM_ERR_OUTPUT_NOT_EMPTY;
  }
  if (config == NULL || allocator == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (config->struct_size != (uint32_t)sizeof(*config) ||
      config->abi_version != UIM_ABI_VERSION_1 ||
      allocator->struct_size != (uint32_t)sizeof(*allocator) ||
      allocator->abi_version != UIM_ABI_VERSION_1) {
    return UIM_ERR_ABI_MISMATCH;
  }
  if (config->flags != UINT64_C(0) || !uim_reserved_is_zero(config->reserved) ||
      !uim_reserved_is_zero(allocator->reserved) ||
      allocator->allocate == NULL || allocator->deallocate == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (!uim_size_to_u64(size, &required) ||
      required > allocator->instance_budget_bytes) {
    return UIM_ERR_BUDGET_EXCEEDED;
  }

  core = (uim_core_t *)allocator->allocate(allocator->context, size, alignment);
  if (core == NULL) {
    return UIM_ERR_OUT_OF_MEMORY;
  }
  if (((uintptr_t)core % alignment) != 0U) {
    allocator->deallocate(allocator->context, core, size, alignment);
    return UIM_ERR_INTERNAL;
  }

  memset(core, 0, sizeof(*core));
  core->allocator = *allocator;
  core->budget_used = required;
  core->state = UIM_STATE_CREATED;
  *out_core = core;
  return UIM_OK;
}

uim_status_t uim_core_init(uim_core_t *core) {
  if (core == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (!uim_state_is_live(core->state)) {
    return UIM_ERR_INTERNAL;
  }
  if (core->state != UIM_STATE_CREATED) {
    return UIM_ERR_INVALID_STATE;
  }

  /* CORE-001 has no init-time resources; this transition is synchronous. */
  core->state = UIM_STATE_INITIALIZING;
  core->state = UIM_STATE_READY;
  return UIM_OK;
}

uim_status_t uim_core_start(uim_core_t *core) {
  if (core == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (!uim_state_is_live(core->state)) {
    return UIM_ERR_INTERNAL;
  }
  if (core->state != UIM_STATE_READY) {
    return UIM_ERR_INVALID_STATE;
  }
  if (uim_core_runtime_is_faulted(core->runtime))
    return UIM_ERR_BUSY;
  core->state = UIM_STATE_STARTING;
  core->state = UIM_STATE_RUNNING;
  return UIM_OK;
}

uim_status_t uim_core_request_stop(uim_core_t *core) {
  if (core == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (!uim_state_is_live(core->state)) {
    return UIM_ERR_INTERNAL;
  }
  if (core->state == UIM_STATE_STOPPED) {
    return UIM_OK;
  }
  if (core->state != UIM_STATE_RUNNING) {
    return UIM_ERR_INVALID_STATE;
  }
  if (core->runtime != NULL) {
    uim_status_t preflight = uim_core_runtime_stop_preflight(core->runtime);
    if (preflight != UIM_OK) return preflight;
  }

  core->state = UIM_STATE_QUIESCING;
  core->state = UIM_STATE_STOPPED;
  return UIM_OK;
}

uim_status_t uim_core_get_state(const uim_core_t *core,
                                uim_core_state_t *out_state) {
  if (core == NULL || out_state == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (!uim_state_is_live(core->state)) {
    return UIM_ERR_INTERNAL;
  }
  *out_state = core->state;
  return UIM_OK;
}

uim_status_t uim_core_destroy(uim_core_t **inout_core) {
  uim_core_t *core;
  uim_allocator_v1_t allocator;
  size_t size = sizeof(uim_core_t);
  size_t alignment = _Alignof(uim_core_t);

  if (inout_core == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  core = *inout_core;
  if (core == NULL) {
    return UIM_OK;
  }
  if (!uim_state_is_live(core->state)) {
    return UIM_ERR_INTERNAL;
  }
  if (core->state == UIM_STATE_RUNNING) {
    return UIM_ERR_INVALID_STATE;
  }
  if (core->state == UIM_STATE_INITIALIZING ||
      core->state == UIM_STATE_STARTING || core->state == UIM_STATE_QUIESCING) {
    return UIM_ERR_BUSY;
  }
  if (core->state != UIM_STATE_CREATED && core->state != UIM_STATE_READY &&
      core->state != UIM_STATE_STOPPED && core->state != UIM_STATE_FAILED) {
    return UIM_ERR_INVALID_STATE;
  }
  if (core->runtime != NULL)
    return UIM_ERR_BUSY;
  {
    uim_status_t preflight = uim_memory_destroy_preflight(core);
    if (preflight != UIM_OK) {
      return preflight;
    }
  }

  allocator = core->allocator;
  uim_memory_destroy_all(core);
  allocator.deallocate(allocator.context, core, size, alignment);
  *inout_core = NULL;
  return UIM_OK;
}
