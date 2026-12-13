#ifndef UIM_CORE_MEMORY_INTERNAL_H
#define UIM_CORE_MEMORY_INTERNAL_H

#include "uim/core.h"

#include <stddef.h>
#include <stdint.h>

typedef struct uim_pool uim_pool_t;

typedef struct uim_pool_config {
  size_t capacity;
  size_t object_size;
  size_t alignment;
} uim_pool_config_t;

/* Private diagnostic snapshot. high_water_objects is the per-Core maximum
   simultaneous number of checked-out objects since creation. */
typedef struct uim_memory_stats {
  uint64_t budget_bytes;
  uint64_t committed_bytes;
  size_t live_pools;
  size_t live_objects;
  size_t high_water_objects;
} uim_memory_stats_t;

uim_status_t uim_pool_open(uim_core_t *owner,
                           const uim_pool_config_t *config,
                           uim_pool_t **out_pool);
int uim_pool_belongs_to(const uim_pool_t *pool, const uim_core_t *owner);
uim_status_t uim_pool_take(uim_pool_t *pool, void **out_object);
uim_status_t uim_pool_release(uim_pool_t *pool, void **inout_object);
uim_status_t uim_pool_close(uim_pool_t **inout_pool);
uim_status_t uim_core_memory_stats(const uim_core_t *owner,
                                   uim_memory_stats_t *out_stats);

/* Destroy helpers are internal to the Core implementation. Preflight is
   read-only and validates every pool before destroy_all releases any pool. */
uim_status_t uim_memory_destroy_preflight(const uim_core_t *owner);
void uim_memory_destroy_all(uim_core_t *owner);

#endif
