#include "uim/core_task.h"

#ifdef __cplusplus
#define UIM_STATIC_ASSERT(c, m) static_assert((c), m)
#else
#define UIM_STATIC_ASSERT(c, m) _Static_assert((c), m)
#endif

UIM_STATIC_ASSERT(sizeof(uim_task_id_v1_t) == 16, "Task ID v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_task_manager_config_v1_t) == 40,
                  "Task Manager config v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_task_descriptor_v1_t) == 112,
                  "Task descriptor v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_task_view_v1_t) == 112,
                  "Task view v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_task_assignment_v1_t) == 80,
                  "Task assignment v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_task_descriptor_v1_t, description_size) == 24,
                  "Task description size offset");
UIM_STATIC_ASSERT(offsetof(uim_task_descriptor_v1_t, description) == 32,
                  "Task description pointer offset");
UIM_STATIC_ASSERT(offsetof(uim_task_descriptor_v1_t, deadline) == 40,
                  "Task deadline offset");
UIM_STATIC_ASSERT(offsetof(uim_task_descriptor_v1_t, reserved) == 96,
                  "Task descriptor reserved offset");
UIM_STATIC_ASSERT(offsetof(uim_task_view_v1_t, id) == 32,
                  "Task ID offset");
UIM_STATIC_ASSERT(offsetof(uim_task_view_v1_t, capability_id) == 48,
                  "Capability ID offset");
UIM_STATIC_ASSERT(offsetof(uim_task_view_v1_t, operation_id) == 64,
                  "Operation ID offset");
UIM_STATIC_ASSERT(offsetof(uim_task_view_v1_t, reserved) == 96,
                  "Task view reserved offset");
UIM_STATIC_ASSERT(offsetof(uim_task_assignment_v1_t, task_id) == 16,
                  "Task assignment ID offset");
UIM_STATIC_ASSERT(offsetof(uim_task_assignment_v1_t, device_id) == 32,
                  "Task assignment device ID offset");
UIM_STATIC_ASSERT(offsetof(uim_task_assignment_v1_t, remote_request_id) == 56,
                  "Task assignment request ID offset");

int main(void) {
  return uim_core_task_abi_version() == UIM_CORE_TASK_ABI_VERSION_1 ? 0 : 1;
}
