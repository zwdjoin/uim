#include "uim/core_provider_registry.h"

_Static_assert(sizeof(uim_provider_registry_config_v1_t) == 32,
               "registry config v1 ABI size");
_Static_assert(sizeof(uim_provider_descriptor_v1_t) == 72,
               "provider descriptor v1 ABI size");
_Static_assert(sizeof(uim_provider_view_v1_t) == 72,
               "provider view v1 ABI size");
_Static_assert(offsetof(uim_provider_descriptor_v1_t, operation_kinds) == 24,
               "provider kind offset");
int main(void) { return 0; }
