#include "uim/core_identity.h"

#ifdef __cplusplus
#define UIM_STATIC_ASSERT static_assert
#else
#define UIM_STATIC_ASSERT _Static_assert
#endif

UIM_STATIC_ASSERT(sizeof(uim_identity_trusted_device_v1_t) == 64,
                  "trusted device v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_identity_trusted_device_v1_t, public_key) == 16,
                  "trusted public key offset");
UIM_STATIC_ASSERT(offsetof(uim_identity_trusted_device_v1_t, reserved) == 48,
                  "trusted reserved offset");
UIM_STATIC_ASSERT(sizeof(uim_core_identity_config_v1_t) == 96,
                  "identity config v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_identity_config_v1_t, max_neighbors) == 56,
                  "identity max neighbors offset");
UIM_STATIC_ASSERT(offsetof(uim_core_identity_config_v1_t, reserved) == 80,
                  "identity config reserved offset");
UIM_STATIC_ASSERT(sizeof(uim_core_identity_neighbor_v1_t) == 72,
                  "identity neighbor v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_identity_neighbor_v1_t, expires_at_ns) == 48,
                  "identity neighbor expiry offset");
UIM_STATIC_ASSERT(sizeof(uim_core_authenticated_message_view_v1_t) == 88,
                  "authenticated message v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_authenticated_message_view_v1_t,
                           source_device_id) == 16,
                  "authenticated source identity offset");
UIM_STATIC_ASSERT(offsetof(uim_core_authenticated_message_view_v1_t,
                           source_address) == 32,
                  "authenticated locator offset");

#ifndef UIM_ABI_LAYOUT_ONLY
int main(void) { return 0; }
#endif
