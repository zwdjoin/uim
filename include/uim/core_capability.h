#ifndef UIM_CORE_CAPABILITY_H
#define UIM_CORE_CAPABILITY_H

#include "uim/core_provider_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UIM_CAPABILITY_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_CAPABILITY_MAX_PARAMETER_BYTES UINT32_C(128)
#define UIM_CAPABILITY_ERR_NOT_FOUND INT32_C(19)

/* opaque[0] is the Handle-registry Core instance domain; opaque[1] is a
 * Runtime-local nonzero sequence that is never reused during that Runtime. */
typedef struct uim_capability_id_v1 { uint64_t opaque[2]; } uim_capability_id_v1_t;
typedef struct uim_capability_registry_config_v1 {
  uint32_t struct_size, abi_version;
  uint64_t capacity, parameter_byte_budget, reserved[2];
} uim_capability_registry_config_v1_t;
typedef struct uim_capability_descriptor_v1 {
  uint32_t struct_size, abi_version, capability_kind, operation_kind_count;
  uint64_t logical_provider_id;
  uint32_t operation_kinds[UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS];
  uint32_t parameter_size, flags;
  uint8_t parameter_bytes[UIM_CAPABILITY_MAX_PARAMETER_BYTES];
  uint64_t reserved[2];
} uim_capability_descriptor_v1_t;
typedef uim_capability_descriptor_v1_t uim_capability_view_v1_t;

/* Configure/create are READY-only and must precede Core start. Query is
 * read-only while the Runtime exists, including STOPPED. Release is a
 * STOPPED-only teardown operation and returns BUSY while relevant operations,
 * completions, periodic sources, or UNKNOWN resources remain. Runtime close
 * is BUSY until all instances are released. All calls are externally
 * serialized, matching the Runtime Host contract. */
uint32_t uim_capability_abi_version(void);
uim_status_t uim_core_capability_registry_configure(
    uim_core_runtime_t *, const uim_capability_registry_config_v1_t *);
uim_status_t uim_core_capability_create(uim_core_runtime_t *,
    const uim_capability_descriptor_v1_t *, uim_capability_id_v1_t *);
/* Enumerates the Core's actual Capability Registry in registry order. Count
 * and at are read-only while the Runtime exists, including after STOPPED. */
uim_status_t uim_core_capability_count(const uim_core_runtime_t *,
    uint64_t *out_count);
uim_status_t uim_core_capability_at(const uim_core_runtime_t *, uint64_t index,
    uim_capability_id_v1_t *out_id, uim_capability_view_v1_t *out_view);
uim_status_t uim_core_capability_query(const uim_core_runtime_t *,
    const uim_capability_id_v1_t *, uim_capability_view_v1_t *);
uim_status_t uim_core_capability_release(uim_core_runtime_t *,
    const uim_capability_id_v1_t *);

#ifdef __cplusplus
}
#endif
#endif
