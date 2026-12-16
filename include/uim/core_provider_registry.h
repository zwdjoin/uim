#ifndef UIM_CORE_PROVIDER_REGISTRY_H
#define UIM_CORE_PROVIDER_REGISTRY_H

#include "uim/core_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_PROVIDER_REGISTRY_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS UINT32_C(8)
#define UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND INT32_C(17)
#define UIM_PROVIDER_REGISTRY_ERR_DUPLICATE INT32_C(18)

typedef struct uim_provider_registry_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t capacity;
  uint64_t reserved[2];
} uim_provider_registry_config_v1_t;

typedef struct uim_provider_descriptor_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t logical_provider_id;
  uint32_t operation_kind_count;
  uint32_t flags;
  uint32_t operation_kinds[UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS];
  uint64_t reserved[2];
} uim_provider_descriptor_v1_t;

typedef struct uim_provider_view_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t logical_provider_id;
  uint32_t operation_kind_count;
  uint32_t flags;
  uint32_t operation_kinds[UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS];
  uint64_t reserved[2];
} uim_provider_view_v1_t;

/* Registry calls are serialized by the embedding Host; v1 is not internally
 * synchronized. Configure exactly once after Runtime open and before Core
 * start. Registration is allowed only while Core is READY. Operations and
 * periodic sources must reference a registered logical ID and advertised
 * kind. Replace/unregister fail BUSY while Operations, completions, UNKNOWN
 * outcomes, periodic sources, or Capability references remain. Query is
 * read-only and remains available after Core reaches STOPPED. Unregister is
 * allowed after STOPPED only when all references and outstanding work have
 * been drained; otherwise it returns BUSY without changing registry state.
 * Register and replace remain unavailable after STOPPED. registry_close
 * requires STOPPED and an empty registry. If no registry is configured, the
 * legacy explicit Provider ABI remains available unchanged. */
uint32_t uim_provider_registry_abi_version(void);
uim_status_t uim_core_runtime_provider_registry_configure(
    uim_core_runtime_t *runtime,
    const uim_provider_registry_config_v1_t *config);
uim_status_t uim_core_runtime_provider_register(
    uim_core_runtime_t *runtime,
    const uim_provider_descriptor_v1_t *descriptor);
uim_status_t uim_core_runtime_provider_query(
    const uim_core_runtime_t *runtime, uint64_t logical_provider_id,
    uim_provider_view_v1_t *out_view);
uim_status_t uim_core_runtime_provider_replace(
    uim_core_runtime_t *runtime, uint64_t logical_provider_id,
    const uim_provider_descriptor_v1_t *descriptor);
uim_status_t uim_core_runtime_provider_unregister(
    uim_core_runtime_t *runtime, uint64_t logical_provider_id);
uim_status_t
uim_core_runtime_provider_registry_close(uim_core_runtime_t *runtime);

#ifdef __cplusplus
}
#endif

#endif
