#ifndef UIM_CAPABILITY_REGISTRY_INTERNAL_H
#define UIM_CAPABILITY_REGISTRY_INTERNAL_H

#include "handle_internal.h"
#include "provider_registry_internal.h"
#include "uim/core_capability.h"

typedef struct uim_capability_registry uim_capability_registry_t;
uim_status_t uim_capability_registry_open(uim_core_t *, uim_handle_registry_t *,
    uim_provider_registry_t *, size_t, size_t, uim_capability_registry_t **);
uim_status_t uim_capability_registry_create(uim_capability_registry_t *,
    const uim_capability_descriptor_v1_t *, uim_capability_id_v1_t *);
uim_status_t uim_capability_registry_query(const uim_capability_registry_t *,
    const uim_capability_id_v1_t *, uim_capability_view_v1_t *);
size_t uim_capability_registry_count(const uim_capability_registry_t *);
size_t uim_capability_registry_capacity(const uim_capability_registry_t *);
uim_status_t uim_capability_registry_at(const uim_capability_registry_t *,
    size_t, uim_capability_id_v1_t *, uim_capability_view_v1_t *);
uim_status_t uim_capability_registry_release(uim_capability_registry_t *,
    const uim_capability_id_v1_t *);
uim_status_t uim_capability_registry_preflight_close(
    const uim_capability_registry_t *);
uim_status_t uim_capability_registry_close(uim_capability_registry_t **);
int uim_capability_registry_belongs_to(const uim_capability_registry_t *,
    const uim_core_t *);
#endif
