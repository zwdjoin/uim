#ifndef UIM_CORE_HANDLE_INTERNAL_H
#define UIM_CORE_HANDLE_INTERNAL_H

#include "uim/core.h"

typedef struct uim_handle_registry uim_handle_registry_t;
typedef struct uim_handle {
  uint64_t instance_domain;
  uint32_t slot;
  uint64_t generation;
} uim_handle_t;
typedef enum uim_handle_status {
  UIM_HANDLE_OK, UIM_HANDLE_INVALID, UIM_HANDLE_INVALID_HANDLE,
  UIM_HANDLE_FULL, UIM_HANDLE_EXHAUSTED, UIM_HANDLE_BUSY,
  UIM_HANDLE_OVERFLOW, UIM_HANDLE_BUDGET_EXCEEDED,
  UIM_HANDLE_NO_MEMORY, UIM_HANDLE_INTERNAL
} uim_handle_status_t;

/* Private, externally serialized registry. Objects remain caller-owned and
   must stay alive and stationary until release. resolve returns a borrow valid
   only until release/object destruction. Handles cannot survive process/fork.
   bind leaves its output untouched on failure; resolve/release clear outputs.
   open writes NULL on failure. Never overwrite a live registry via open. */
uim_handle_status_t uim_handle_registry_open(uim_core_t *owner, size_t capacity,
                                            uim_handle_registry_t **out_registry);
int uim_handle_registry_belongs_to(const uim_handle_registry_t *registry,
                                   const uim_core_t *owner);
uim_handle_status_t uim_handle_registry_new_id_domain(uint64_t *out_domain);
uim_handle_status_t uim_handle_bind(uim_handle_registry_t *registry, void *object,
                                   uim_handle_t *out_handle);
uim_handle_status_t uim_handle_resolve(const uim_handle_registry_t *registry,
                                      uim_handle_t handle, void **out_object);
uim_handle_status_t uim_handle_release(uim_handle_registry_t *registry,
                                      uim_handle_t handle, void **out_object);
uim_handle_status_t uim_handle_registry_close(uim_handle_registry_t **registry);

#ifdef UIM_HANDLE_TESTING
/* Only in a separately compiled test target, absent from production library.
   Set generation on a currently live slot and return its updated handle.
   The monotonic counter hook only advances; exhaustion tests run last. */
uim_handle_status_t uim_handle_test_generation(uim_handle_registry_t *registry,
                                               uim_handle_t *handle,
                                               uint64_t generation);
int uim_handle_test_advance_domain(uint64_t last_issued);
#endif
#endif
