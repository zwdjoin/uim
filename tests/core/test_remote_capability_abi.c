#include "uim/core_remote_capability.h"

#include <assert.h>
#include <stddef.h>

#ifdef __cplusplus
#define UIM_STATIC_ASSERT static_assert
#else
#define UIM_STATIC_ASSERT _Static_assert
#endif

UIM_STATIC_ASSERT(sizeof(uim_core_remote_capability_config_v1_t) == 64U,
               "remote capability config ABI changed");
UIM_STATIC_ASSERT(sizeof(uim_core_remote_capability_peer_v1_t) == 32U,
               "remote capability peer ABI changed");
UIM_STATIC_ASSERT(sizeof(uim_remote_capability_reference_v1_t) == 96U,
               "remote reference ABI changed");
UIM_STATIC_ASSERT(sizeof(uim_remote_capability_descriptor_v1_t) == 48U,
               "remote descriptor ABI changed");
UIM_STATIC_ASSERT(offsetof(uim_core_remote_capability_response_v1_t,
                        capabilities) == 80U,
               "remote response layout changed");
UIM_STATIC_ASSERT(sizeof(uim_core_remote_capability_response_v1_t) == 192U,
               "remote response ABI changed");

int main(void) {
  assert(uim_core_remote_capability_abi_version() ==
         UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1);
  return 0;
}
