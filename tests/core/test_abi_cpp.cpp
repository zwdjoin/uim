#include "uim/core.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C" void uim_test_c_layout(std::uint64_t out[16]);
extern "C" void *uim_cpp_test_allocate(void *context, std::size_t size,
                                        std::size_t alignment) {
  (void)context;
  (void)alignment;
  return std::malloc(size);
}
extern "C" void uim_cpp_test_deallocate(void *context, void *ptr,
                                         std::size_t size,
                                         std::size_t alignment) {
  (void)context;
  (void)size;
  (void)alignment;
  std::free(ptr);
}

int main() {
  std::uint64_t c_layout[16] = {};
  const std::uint64_t cpp_layout[16] = {
      sizeof(uim_status_t),
      sizeof(uim_core_state_t),
      sizeof(void *),
      sizeof(uim_allocator_v1_t),
      alignof(uim_allocator_v1_t),
      offsetof(uim_allocator_v1_t, context),
      offsetof(uim_allocator_v1_t, allocate),
      offsetof(uim_allocator_v1_t, deallocate),
      offsetof(uim_allocator_v1_t, instance_budget_bytes),
      offsetof(uim_allocator_v1_t, reserved),
      sizeof(uim_core_config_v1_t),
      alignof(uim_core_config_v1_t),
      offsetof(uim_core_config_v1_t, flags),
      offsetof(uim_core_config_v1_t, reserved),
      UIM_ABI_VERSION_1,
      sizeof(std::size_t)};

  uim_test_c_layout(c_layout);
  uim_core_config_v1_t config{};
  config.struct_size = static_cast<std::uint32_t>(sizeof(config));
  config.abi_version = UIM_ABI_VERSION_1;
  uim_allocator_v1_t allocator{};
  allocator.struct_size = static_cast<std::uint32_t>(sizeof(allocator));
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.allocate = uim_cpp_test_allocate;
  allocator.deallocate = uim_cpp_test_deallocate;
  allocator.instance_budget_bytes = UINT64_C(4096);
  uim_core_t *core = nullptr;
  uim_core_state_t state = UINT32_MAX;
  if (uim_core_abi_version() != UIM_ABI_VERSION_1 ||
      uim_core_create(&config, &allocator, &core) != UIM_OK || core == nullptr ||
      uim_core_init(core) != UIM_OK ||
      uim_core_get_state(core, &state) != UIM_OK || state != UIM_STATE_READY ||
      uim_core_start(core) != UIM_OK ||
      uim_core_get_state(core, &state) != UIM_OK || state != UIM_STATE_RUNNING ||
      uim_core_request_stop(core) != UIM_OK ||
      uim_core_get_state(core, &state) != UIM_OK || state != UIM_STATE_STOPPED ||
      uim_core_destroy(&core) != UIM_OK || core != nullptr) {
    std::fputs("FAIL C++17 calls into the C ABI\n", stderr);
    return 1;
  }
  for (std::size_t i = 0; i < 16U; ++i) {
    if (c_layout[i] != cpp_layout[i]) {
      std::fprintf(stderr, "FAIL C/C++ ABI layout field %zu: C=%llu C++=%llu\n",
                   i, static_cast<unsigned long long>(c_layout[i]),
                   static_cast<unsigned long long>(cpp_layout[i]));
      return 1;
    }
  }
  std::printf("PASS C++17 calls C ABI and matches C11 layout: pointer=%zu allocator=%zu/%zu config=%zu/%zu\n",
              sizeof(void *), sizeof(uim_allocator_v1_t),
              alignof(uim_allocator_v1_t), sizeof(uim_core_config_v1_t),
              alignof(uim_core_config_v1_t));
  return 0;
}
