#include "uim/core_routing.h"

#ifdef __cplusplus
#define UIM_STATIC_ASSERT static_assert
#else
#define UIM_STATIC_ASSERT _Static_assert
#endif

UIM_STATIC_ASSERT(sizeof(uim_core_routing_config_v1_t) == 80,
                  "routing config v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_routing_config_v1_t, route_capacity) == 8,
                  "routing capacity offset");
UIM_STATIC_ASSERT(offsetof(uim_core_routing_config_v1_t, max_hops) == 40,
                  "routing hop limit offset");
UIM_STATIC_ASSERT(offsetof(uim_core_routing_config_v1_t, reserved) == 64,
                  "routing config reserved offset");
UIM_STATIC_ASSERT(sizeof(uim_core_routing_metrics_v1_t) == 128,
                  "routing metrics v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_routing_metrics_v1_t, route_count) == 88,
                  "routing count offset");
UIM_STATIC_ASSERT(offsetof(uim_core_routing_metrics_v1_t, reserved) == 112,
                  "routing metrics reserved offset");

#ifndef UIM_ABI_LAYOUT_ONLY
int main(void) {
  return uim_core_routing_abi_version() == UIM_CORE_ROUTING_ABI_VERSION_1
      ? 0 : 1;
}
#endif
