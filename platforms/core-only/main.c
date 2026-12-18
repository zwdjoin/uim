#include "uim/core_runtime.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct platform_context {
  uint64_t budget_bytes;
  uint64_t live_bytes;
  uint64_t peak_bytes;
  uint64_t monotonic_ns;
  uint64_t time_domain_id;
  uint64_t epoch_id;
} platform_context_t;

static void *platform_allocate(void *context, size_t size, size_t alignment) {
  platform_context_t *platform = (platform_context_t *)context;
  void *storage;
  if (alignment == 0U || alignment > _Alignof(max_align_t) ||
      _Alignof(max_align_t) % alignment != 0U ||
      platform->live_bytes > platform->budget_bytes ||
      (uint64_t)size > platform->budget_bytes - platform->live_bytes)
    return NULL;
  storage = malloc(size);
  if (storage == NULL) return NULL;
  platform->live_bytes += (uint64_t)size;
  if (platform->live_bytes > platform->peak_bytes)
    platform->peak_bytes = platform->live_bytes;
  return storage;
}

static void platform_deallocate(void *context, void *storage, size_t size,
                                size_t alignment) {
  platform_context_t *platform = (platform_context_t *)context;
  (void)alignment;
  if (storage == NULL) return;
  if ((uint64_t)size <= platform->live_bytes)
    platform->live_bytes -= (uint64_t)size;
  free(storage);
}

static uim_time_point_v1_t platform_clock_read(
    const platform_context_t *platform) {
  uim_time_point_v1_t now;
  memset(&now, 0, sizeof(now));
  now.struct_size = (uint32_t)sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = platform->time_domain_id;
  now.epoch_id = platform->epoch_id;
  now.nanoseconds = platform->monotonic_ns;
  return now;
}

static int report_error(const char *operation, uim_status_t status) {
  fprintf(stderr, "%s failed: status=%d\n", operation, (int)status);
  return 1;
}

static int cleanup_after_failure(uim_core_t **core,
                                uim_core_runtime_t **runtime) {
  uim_status_t status;
  uim_core_state_t state;
  if (*runtime != NULL) {
    status = uim_core_runtime_quiesce(*runtime);
    if (status != UIM_OK) return report_error("cleanup: runtime quiesce", status);
    status = uim_core_get_state(*core, &state);
    if (status != UIM_OK) return report_error("cleanup: core state", status);
    if (state == UIM_STATE_RUNNING) {
      status = uim_core_request_stop(*core);
      if (status != UIM_OK) return report_error("cleanup: core stop", status);
    } else if (state != UIM_STATE_READY && state != UIM_STATE_STOPPED) {
      return report_error("cleanup: core not safely stoppable", UIM_ERR_BUSY);
    }
    status = uim_core_runtime_close(runtime);
    if (status != UIM_OK) return report_error("cleanup: runtime close", status);
  }
  if (*core != NULL) {
    status = uim_core_destroy(core);
    if (status != UIM_OK) return report_error("cleanup: core destroy", status);
  }
  return 0;
}

int main(void) {
  platform_context_t platform = {
      UINT64_C(256) * UINT64_C(1024), 0U, 0U, 0U, 1U, 1U};
  uim_allocator_v1_t allocator;
  uim_core_config_v1_t core_config;
  uim_core_runtime_config_v1_t runtime_config;
  uim_core_poll_result_v1_t poll_result;
  uim_core_t *core = NULL;
  uim_core_runtime_t *runtime = NULL;
  uim_time_point_v1_t now;
  uim_status_t status;

  memset(&allocator, 0, sizeof(allocator));
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &platform;
  allocator.allocate = platform_allocate;
  allocator.deallocate = platform_deallocate;
  allocator.instance_budget_bytes = platform.budget_bytes;

  memset(&core_config, 0, sizeof(core_config));
  core_config.struct_size = (uint32_t)sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  status = uim_core_create(&core_config, &allocator, &core);
  if (status != UIM_OK) return report_error("uim_core_create", status);
  status = uim_core_init(core);
  if (status != UIM_OK) goto fail;

  memset(&runtime_config, 0, sizeof(runtime_config));
  runtime_config.struct_size = (uint32_t)sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = 8U;
  runtime_config.max_event_payload_bytes = 128U;
  runtime_config.timer_capacity = 4U;
  runtime_config.operation_capacity = 4U;
  runtime_config.completion_capacity = 4U;
  runtime_config.max_request_bytes = 128U;
  runtime_config.max_result_bytes = 128U;
  runtime_config.time_domain_id = platform.time_domain_id;
  runtime_config.epoch_id = platform.epoch_id;
  status = uim_core_runtime_open(core, &runtime_config, &runtime);
  if (status != UIM_OK) goto fail;
  status = uim_core_start(core);
  if (status != UIM_OK) goto fail;

  memset(&poll_result, 0, sizeof(poll_result));
  poll_result.struct_size = (uint32_t)sizeof(poll_result);
  poll_result.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  poll_result.next_wake.struct_size = (uint32_t)sizeof(poll_result.next_wake);
  poll_result.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now = platform_clock_read(&platform);
  status = uim_core_runtime_poll(runtime, &now, 8U, &poll_result);
  if (status != UIM_OK) goto fail;
  platform.monotonic_ns += UINT64_C(1000000);
  now = platform_clock_read(&platform);
  status = uim_core_runtime_poll(runtime, &now, 8U, &poll_result);
  if (status != UIM_OK) goto fail;

  status = uim_core_runtime_quiesce(runtime);
  if (status != UIM_OK) goto fail;
  status = uim_core_request_stop(core);
  if (status != UIM_OK) goto fail;
  status = uim_core_runtime_close(&runtime);
  if (status != UIM_OK) goto fail;
  status = uim_core_destroy(&core);
  if (status != UIM_OK) return report_error("uim_core_destroy", status);
  if (platform.live_bytes != 0U) {
    fprintf(stderr, "allocator leak: %llu bytes remain\n",
            (unsigned long long)platform.live_bytes);
    return 1;
  }

  printf("core_abi=0x%08x runtime_abi=0x%08x time_domain=%llu epoch=%llu "
         "allocator_peak_bytes=%llu clean_close=true\n",
         (unsigned int)uim_core_abi_version(),
         (unsigned int)uim_core_runtime_abi_version(),
         (unsigned long long)platform.time_domain_id,
         (unsigned long long)platform.epoch_id,
         (unsigned long long)platform.peak_bytes);
  return 0;

fail:
  (void)report_error("Core platform demo", status);
  (void)cleanup_after_failure(&core, &runtime);
  return 1;
}
