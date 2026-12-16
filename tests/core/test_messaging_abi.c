#include "uim/core_messaging.h"

#ifdef __cplusplus
#define UIM_STATIC_ASSERT static_assert
#else
#define UIM_STATIC_ASSERT _Static_assert
#endif

UIM_STATIC_ASSERT(sizeof(uim_core_messaging_config_v1_t) == 64,
                  "messaging config v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_messaging_config_v1_t, local_address) == 8,
                  "messaging address offset");
UIM_STATIC_ASSERT(offsetof(uim_core_messaging_config_v1_t, reserved) == 48,
                  "messaging config reserved offset");
UIM_STATIC_ASSERT(sizeof(uim_core_message_id_v1_t) == 32,
                  "message ID v1 ABI size");
UIM_STATIC_ASSERT(sizeof(uim_core_message_view_v1_t) == 72,
                  "message view v1 ABI size");
UIM_STATIC_ASSERT(offsetof(uim_core_message_view_v1_t, source_address) == 16,
                  "message view address offset");
UIM_STATIC_ASSERT(offsetof(uim_core_message_view_v1_t, reserved) == 56,
                  "message view reserved offset");

#ifndef UIM_ABI_LAYOUT_ONLY
int main(void) { return 0; }
#endif
