#ifndef UIM_CORE_DEVICE_INTERNAL_H
#define UIM_CORE_DEVICE_INTERNAL_H

#include "uim/core.h"

struct uim_core {
  uim_allocator_v1_t allocator;
  uint64_t budget_used;
  uim_core_state_t state;
};

#endif
