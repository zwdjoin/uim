#include "uim/core_resource.h"

#include <assert.h>
#include <stddef.h>

#ifdef __cplusplus
#define UIM_RESOURCE_STATIC_ASSERT static_assert
#else
#define UIM_RESOURCE_STATIC_ASSERT _Static_assert
#endif

UIM_RESOURCE_STATIC_ASSERT(sizeof(uim_core_resource_config_v1_t) == 64U,
    "resource config ABI changed");
UIM_RESOURCE_STATIC_ASSERT(sizeof(uim_core_resource_peer_v1_t) == 32U,
    "resource peer ABI changed");
UIM_RESOURCE_STATIC_ASSERT(sizeof(uim_core_resource_snapshot_v1_t) == 128U,
    "resource snapshot ABI changed");
UIM_RESOURCE_STATIC_ASSERT(offsetof(uim_core_resource_response_v1_t, snapshot) == 48U,
    "resource response snapshot offset changed");
UIM_RESOURCE_STATIC_ASSERT(sizeof(uim_core_resource_response_v1_t) == 192U,
    "resource response ABI changed");
UIM_RESOURCE_STATIC_ASSERT(offsetof(uim_core_resource_cache_entry_v1_t, snapshot) == 56U,
    "resource cache snapshot offset changed");
UIM_RESOURCE_STATIC_ASSERT(sizeof(uim_core_resource_cache_entry_v1_t) == 200U,
    "resource cache ABI changed");

int main(void) {
  assert(UIM_CORE_RESOURCE_REQUIRED_MESSAGE_PAYLOAD_V1 ==
         UIM_CORE_RESOURCE_MAX_QUERY_PAYLOAD_V1 +
         UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1);
  return 0;
}
