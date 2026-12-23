#include "uim/core.h"
#include "uim/core_runtime.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

K_HEAP_DEFINE(uim_core_heap, CONFIG_UIM_CORE_HEAP_SIZE);

static void *core_allocate(void *context, size_t size, size_t alignment) {
  struct k_heap *heap = context;
  if (heap == NULL || size == 0U || alignment == 0U) return NULL;
  return k_heap_aligned_alloc(heap, alignment, size, K_NO_WAIT);
}

static void core_deallocate(void *context, void *ptr, size_t size,
                            size_t alignment) {
  (void)size;
  (void)alignment;
  if (context != NULL && ptr != NULL)
    k_heap_free((struct k_heap *)context, ptr);
}

static int report_failure(const char *operation, uim_status_t status) {
  printk("UIM_CORE_FAIL op=%s status=%d\n", operation, (int)status);
  return 1;
}

int main(void) {
  uim_allocator_v1_t allocator;
  uim_core_config_v1_t core_config;
  uim_core_runtime_config_v1_t runtime_config;
  uim_core_poll_result_v1_t poll_result;
  uim_time_point_v1_t now;
  uim_core_t *core = NULL;
  uim_core_runtime_t *runtime = NULL;
  uim_core_state_t state;
  uim_status_t status;
  int failed = 0;

  memset(&allocator, 0, sizeof(allocator));
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &uim_core_heap;
  allocator.allocate = core_allocate;
  allocator.deallocate = core_deallocate;
  allocator.instance_budget_bytes = CONFIG_UIM_CORE_HEAP_SIZE;

  memset(&core_config, 0, sizeof(core_config));
  core_config.struct_size = (uint32_t)sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  status = uim_core_create(&core_config, &allocator, &core);
  if (status != UIM_OK) {
    failed = report_failure("core_create", status);
    goto done;
  }
  status = uim_core_init(core);
  if (status != UIM_OK) {
    failed = report_failure("core_init", status);
    goto done;
  }

  memset(&runtime_config, 0, sizeof(runtime_config));
  runtime_config.struct_size = (uint32_t)sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = 4U;
  runtime_config.max_event_payload_bytes = 64U;
  runtime_config.timer_capacity = 2U;
  runtime_config.operation_capacity = 2U;
  runtime_config.completion_capacity = 2U;
  runtime_config.max_request_bytes = 64U;
  runtime_config.max_result_bytes = 64U;
  runtime_config.time_domain_id = 1U;
  runtime_config.epoch_id = 1U;
  status = uim_core_runtime_open(core, &runtime_config, &runtime);
  if (status != UIM_OK) {
    failed = report_failure("runtime_open", status);
    goto done;
  }
  status = uim_core_start(core);
  if (status != UIM_OK) {
    failed = report_failure("core_start", status);
    goto done;
  }

  memset(&now, 0, sizeof(now));
  now.struct_size = (uint32_t)sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = runtime_config.time_domain_id;
  now.epoch_id = runtime_config.epoch_id;
  now.nanoseconds = (uint64_t)k_uptime_get() * UINT64_C(1000000);
  memset(&poll_result, 0, sizeof(poll_result));
  poll_result.struct_size = (uint32_t)sizeof(poll_result);
  poll_result.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  poll_result.next_wake.struct_size = (uint32_t)sizeof(poll_result.next_wake);
  poll_result.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  status = uim_core_runtime_poll(runtime, &now, 4U, &poll_result);
  if (status != UIM_OK) {
    failed = report_failure("runtime_poll", status);
    goto done;
  }
  status = uim_core_get_state(core, &state);
  if (status != UIM_OK || state != UIM_STATE_RUNNING) {
    failed = report_failure("core_state", status == UIM_OK ? UIM_ERR_INTERNAL : status);
    goto done;
  }
  printk("UIM_CORE_BOOT_OK core_abi=0x%08x runtime_abi=0x%08x\n",
         (unsigned int)uim_core_abi_version(),
         (unsigned int)uim_core_runtime_abi_version());

done:
  if (runtime != NULL) {
    status = uim_core_runtime_quiesce(runtime);
    if (status != UIM_OK && !failed)
      failed = report_failure("runtime_quiesce", status);
  }
  if (core != NULL) {
    status = uim_core_get_state(core, &state);
    if (status == UIM_OK && state == UIM_STATE_RUNNING) {
      status = uim_core_request_stop(core);
      if (status != UIM_OK && !failed)
        failed = report_failure("core_stop", status);
    }
  }
  if (runtime != NULL) {
    status = uim_core_runtime_close(&runtime);
    if (status != UIM_OK && !failed)
      failed = report_failure("runtime_close", status);
  }
  if (core != NULL) {
    status = uim_core_destroy(&core);
    if (status != UIM_OK && !failed)
      failed = report_failure("core_destroy", status);
  }
  return failed;
}
