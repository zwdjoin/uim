#include "uim/core.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void uim_test_c_layout(uint64_t out[16]) {
  out[0] = (uint64_t)sizeof(uim_status_t);
  out[1] = (uint64_t)sizeof(uim_core_state_t);
  out[2] = (uint64_t)sizeof(void *);
  out[3] = (uint64_t)sizeof(uim_allocator_v1_t);
  out[4] = (uint64_t)_Alignof(uim_allocator_v1_t);
  out[5] = (uint64_t)offsetof(uim_allocator_v1_t, context);
  out[6] = (uint64_t)offsetof(uim_allocator_v1_t, allocate);
  out[7] = (uint64_t)offsetof(uim_allocator_v1_t, deallocate);
  out[8] = (uint64_t)offsetof(uim_allocator_v1_t, instance_budget_bytes);
  out[9] = (uint64_t)offsetof(uim_allocator_v1_t, reserved);
  out[10] = (uint64_t)sizeof(uim_core_config_v1_t);
  out[11] = (uint64_t)_Alignof(uim_core_config_v1_t);
  out[12] = (uint64_t)offsetof(uim_core_config_v1_t, flags);
  out[13] = (uint64_t)offsetof(uim_core_config_v1_t, reserved);
  out[14] = (uint64_t)UIM_ABI_VERSION_1;
  out[15] = (uint64_t)sizeof(size_t);
}

#ifndef UIM_ABI_LAYOUT_ONLY
static void *abi_allocate(void *context, size_t size, size_t alignment) {
  (void)context;
  (void)alignment;
  return malloc(size);
}

static void abi_deallocate(void *context, void *ptr, size_t size,
                           size_t alignment) {
  (void)context;
  (void)size;
  (void)alignment;
  free(ptr);
}

int main(void) {
  uim_core_config_v1_t config = {0};
  uim_allocator_v1_t allocator = {0};
  uim_core_t *core = NULL;
  uint64_t layout[16] = {0};

  config.struct_size = (uint32_t)sizeof(config);
  config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.allocate = abi_allocate;
  allocator.deallocate = abi_deallocate;
  allocator.instance_budget_bytes = UINT64_C(4096);
  if (uim_core_create(&config, &allocator, &core) != UIM_OK || core == NULL ||
      uim_core_init(core) != UIM_OK || uim_core_destroy(&core) != UIM_OK ||
      core != NULL) {
    fputs("FAIL C11 ABI create/init/destroy smoke test\n", stderr);
    return EXIT_FAILURE;
  }
  uim_test_c_layout(layout);
  printf("PASS C11 ABI smoke; status=%llu state=%llu allocator=%llu/%llu config=%llu/%llu pointer=%llu\n",
         (unsigned long long)layout[0], (unsigned long long)layout[1],
         (unsigned long long)layout[3], (unsigned long long)layout[4],
         (unsigned long long)layout[10], (unsigned long long)layout[11],
         (unsigned long long)layout[2]);
  return EXIT_SUCCESS;
}
#endif
