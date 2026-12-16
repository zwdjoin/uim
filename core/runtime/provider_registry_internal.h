#ifndef UIM_CORE_PROVIDER_REGISTRY_INTERNAL_H
#define UIM_CORE_PROVIDER_REGISTRY_INTERNAL_H

#include "memory_internal.h"
#include "uim/core_provider_registry.h"

typedef struct uim_provider_registry uim_provider_registry_t;

typedef struct uim_provider_operation_refs {
  size_t active;
  size_t request_pending;
  size_t cancel_pending;
  size_t completion_pending;
  size_t outcome_unknown;
} uim_provider_operation_refs_t;

uim_status_t uim_provider_registry_open(uim_core_t *, size_t,
                                        uim_provider_registry_t **);
int uim_provider_registry_belongs_to(const uim_provider_registry_t *,
                                     const uim_core_t *);
uim_status_t uim_provider_registry_close(uim_provider_registry_t **);
uim_status_t uim_provider_registry_preflight_close(
    const uim_provider_registry_t *);
uim_status_t uim_provider_registry_register(
    uim_provider_registry_t *, const uim_provider_descriptor_v1_t *);
uim_status_t uim_provider_registry_query(
    const uim_provider_registry_t *, uint64_t, uim_provider_view_v1_t *);
uim_status_t uim_provider_registry_replace(
    uim_provider_registry_t *, uint64_t,
    const uim_provider_descriptor_v1_t *);
uim_status_t uim_provider_registry_unregister(uim_provider_registry_t *,
                                              uint64_t);
int uim_provider_registry_supports(const uim_provider_registry_t *, uint64_t,
                                   uint32_t);
uim_status_t uim_provider_registry_capability_acquire(
    uim_provider_registry_t *, uint64_t, const uint32_t *, size_t);
uim_status_t uim_provider_registry_capability_release(
    uim_provider_registry_t *, uint64_t, const uint32_t *, size_t);
#endif
