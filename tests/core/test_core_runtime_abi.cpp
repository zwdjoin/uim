#include "uim/core_runtime.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>

extern "C" void uim_test_runtime_layout(std::uint64_t out[16]);
static_assert(sizeof(uim_core_runtime_config_v1_t) == 120);
static_assert(sizeof(uim_time_point_v1_t) == 56);
static_assert(sizeof(uim_core_poll_result_v1_t) == 96);
static_assert(sizeof(uim_event_view_v1_t) == 48);
static_assert(sizeof(uim_operation_id_v1_t) == 16);
static_assert(sizeof(uim_completion_view_v1_t) == 64);
static_assert(sizeof(uim_operation_view_v1_t) == 64);
static_assert(sizeof(uim_provider_request_v1_t) == 72);
static_assert(sizeof(uim_provider_cancel_v1_t) == 72);
int main() {
  std::uint64_t layout[16] = {};
  uim_test_runtime_layout(layout);
  const std::uint64_t cpp[16] = {
      sizeof(uim_core_runtime_config_v1_t),
      alignof(uim_core_runtime_config_v1_t),
      offsetof(uim_core_runtime_config_v1_t, reserved),
      sizeof(uim_time_point_v1_t),
      alignof(uim_time_point_v1_t),
      offsetof(uim_time_point_v1_t, nanoseconds),
      sizeof(uim_core_poll_result_v1_t),
      offsetof(uim_core_poll_result_v1_t, next_wake),
      sizeof(uim_event_view_v1_t),
      offsetof(uim_event_view_v1_t, sequence),
      sizeof(uim_operation_id_v1_t),
      sizeof(uim_completion_view_v1_t),
      offsetof(uim_completion_view_v1_t, completion_sequence),
      sizeof(uim_operation_view_v1_t),
      sizeof(uim_provider_request_v1_t),
      sizeof(uim_provider_cancel_v1_t)};
  for (std::size_t i = 0; i < 16; ++i)
    if (layout[i] != cpp[i]) {
      std::fprintf(stderr, "FAIL ABI layout %zu\n", i);
      return 1;
    }
  if (uim_core_runtime_abi_version() != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return 1;
  std::puts("PASS public Core Runtime C/C++ ABI layout");
  return 0;
}
