#ifndef UIM_CORE_DEVICE_INTERNAL_H
#define UIM_CORE_DEVICE_INTERNAL_H

#include "uim/core.h"

struct uim_core {
  uim_allocator_v1_t allocator;
  uint64_t budget_used;
  size_t live_pools;
  size_t live_objects;
  size_t high_water_objects;
  struct uim_pool *pool_head;
  uim_core_state_t state;
  struct uim_core_runtime *runtime;
};

#endif
