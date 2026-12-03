#ifndef UIM_CORE_H
#define UIM_CORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct uim_core uim_core_t;
typedef int32_t uim_status_t;
typedef uint32_t uim_core_state_t;

#define UIM_ABI_VERSION_1 UINT32_C(0x00010000)

#define UIM_OK INT32_C(0)
#define UIM_ERR_INVALID_ARGUMENT INT32_C(1)
#define UIM_ERR_ABI_MISMATCH INT32_C(2)
#define UIM_ERR_OUT_OF_MEMORY INT32_C(3)
#define UIM_ERR_BUDGET_EXCEEDED INT32_C(4)
#define UIM_ERR_INVALID_STATE INT32_C(5)
#define UIM_ERR_BUSY INT32_C(6)
#define UIM_ERR_INTERNAL INT32_C(7)
#define UIM_ERR_OUTPUT_NOT_EMPTY INT32_C(8)

#define UIM_STATE_CREATED UINT32_C(0)
#define UIM_STATE_INITIALIZING UINT32_C(1)
#define UIM_STATE_READY UINT32_C(2)
#define UIM_STATE_STARTING UINT32_C(3)
#define UIM_STATE_RUNNING UINT32_C(4)
#define UIM_STATE_QUIESCING UINT32_C(5)
#define UIM_STATE_STOPPED UINT32_C(6)
#define UIM_STATE_FAILED UINT32_C(7)

typedef void *(*uim_alloc_fn)(void *context, size_t size, size_t alignment);
typedef void (*uim_free_fn)(void *context, void *ptr, size_t size,
                            size_t alignment);

typedef struct uim_allocator_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  void *context;
  uim_alloc_fn allocate;
  uim_free_fn deallocate;
  uint64_t instance_budget_bytes;
  uint64_t reserved[2];
} uim_allocator_v1_t;

typedef struct uim_core_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t flags;
  uint64_t reserved[2];
} uim_core_config_v1_t;

uint32_t uim_core_abi_version(void);
uim_status_t uim_core_create(const uim_core_config_v1_t *config,
                             const uim_allocator_v1_t *allocator,
                             uim_core_t **out_core);
uim_status_t uim_core_init(uim_core_t *core);
uim_status_t uim_core_start(uim_core_t *core);
uim_status_t uim_core_request_stop(uim_core_t *core);
uim_status_t uim_core_get_state(const uim_core_t *core,
                                uim_core_state_t *out_state);
uim_status_t uim_core_destroy(uim_core_t **inout_core);

#ifdef __cplusplus
}
#endif

#endif
