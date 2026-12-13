#include "uim/core_runtime.h"
#include <stddef.h>
#include <stdint.h>

void uim_test_runtime_layout(uint64_t out[16]) {
  out[0] = sizeof(uim_core_runtime_config_v1_t);
  out[1] = _Alignof(uim_core_runtime_config_v1_t);
  out[2] = offsetof(uim_core_runtime_config_v1_t, reserved);
  out[3] = sizeof(uim_time_point_v1_t);
  out[4] = _Alignof(uim_time_point_v1_t);
  out[5] = offsetof(uim_time_point_v1_t, nanoseconds);
  out[6] = sizeof(uim_core_poll_result_v1_t);
  out[7] = offsetof(uim_core_poll_result_v1_t, next_wake);
  out[8] = sizeof(uim_event_view_v1_t);
  out[9] = offsetof(uim_event_view_v1_t, sequence);
  out[10] = sizeof(uim_operation_id_v1_t);
  out[11] = sizeof(uim_completion_view_v1_t);
  out[12] = offsetof(uim_completion_view_v1_t, completion_sequence);
  out[13] = sizeof(uim_operation_view_v1_t);
  out[14] = sizeof(uim_provider_request_v1_t);
  out[15] = sizeof(uim_provider_cancel_v1_t);
}
