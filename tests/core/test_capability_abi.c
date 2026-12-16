#include "uim/core_capability.h"

#ifdef __cplusplus
#define UIM_STATIC_ASSERT(c, m) static_assert((c), m)
#else
#define UIM_STATIC_ASSERT(c, m) _Static_assert((c), m)
#endif

UIM_STATIC_ASSERT(sizeof(uim_capability_id_v1_t) == 16,
                  "Capability ID v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_capability_registry_config_v1_t) == 40,
                  "Capability Registry config v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_capability_descriptor_v1_t) == 208,
                  "Capability descriptor v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_capability_view_v1_t) == 208,
                  "Capability view v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_capability_registry_config_v1_t, capacity) == 8,
                  "Capability capacity offset");
UIM_STATIC_ASSERT(offsetof(uim_capability_registry_config_v1_t, reserved) == 24,
                  "Capability config reserved offset");
UIM_STATIC_ASSERT(offsetof(uim_capability_descriptor_v1_t, logical_provider_id) == 16,
                  "Capability provider ID offset");
UIM_STATIC_ASSERT(offsetof(uim_capability_descriptor_v1_t, operation_kinds) == 24,
                  "Capability operation kinds offset");
UIM_STATIC_ASSERT(offsetof(uim_capability_descriptor_v1_t, parameter_size) == 56,
                  "Capability parameter size offset");
UIM_STATIC_ASSERT(offsetof(uim_capability_descriptor_v1_t, parameter_bytes) == 64,
                  "Capability parameter offset");
UIM_STATIC_ASSERT(offsetof(uim_capability_descriptor_v1_t, reserved) == 192,
                  "Capability descriptor reserved offset");

int main(void) {
  return uim_capability_abi_version() == UIM_CAPABILITY_ABI_VERSION_1 ? 0 : 1;
}
