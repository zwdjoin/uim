#include "memory_internal.h"

#include "device_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>

#define UIM_NO_SLOT SIZE_MAX

struct uim_pool {
  uim_core_t *owner;
  struct uim_pool *next;
  size_t capacity;
  size_t object_size;
  size_t alignment;
  size_t stride;
  size_t request_size;
  size_t free_head;
  size_t live_count;
  size_t high_water;
  size_t next_offset;
  size_t allocated_offset;
  size_t objects_offset;
};

typedef struct uim_layout {
  size_t stride;
  size_t next_offset;
  size_t allocated_offset;
  size_t objects_offset;
  size_t total_size;
} uim_layout_t;

static int uim_add_size(size_t left, size_t right, size_t *out) {
  if (right > SIZE_MAX - left) {
    return 0;
  }
  *out = left + right;
  return 1;
}

static int uim_mul_size(size_t left, size_t right, size_t *out) {
  if (left != 0U && right > SIZE_MAX / left) {
    return 0;
  }
  *out = left * right;
  return 1;
}

static int uim_round_up(size_t value, size_t alignment, size_t *out) {
  size_t remainder;
  size_t increment;
  if (alignment == 0U) {
    return 0;
  }
  remainder = value % alignment;
  increment = remainder == 0U ? 0U : alignment - remainder;
  return uim_add_size(value, increment, out);
}

static int uim_size_to_u64(size_t value, uint64_t *out) {
  uintmax_t wide = (uintmax_t)value;
  if (wide > (uintmax_t)UINT64_MAX) {
    return 0;
  }
  *out = (uint64_t)wide;
  return 1;
}

static int uim_supported_alignment(size_t alignment) {
#define UIM_MATCH_ALIGN(type) (alignment == _Alignof(type))
  if (alignment == 0U || alignment > _Alignof(max_align_t)) {
    return 0;
  }
  return UIM_MATCH_ALIGN(_Bool) || UIM_MATCH_ALIGN(char) ||
         UIM_MATCH_ALIGN(signed char) || UIM_MATCH_ALIGN(unsigned char) ||
         UIM_MATCH_ALIGN(short) || UIM_MATCH_ALIGN(unsigned short) ||
         UIM_MATCH_ALIGN(int) || UIM_MATCH_ALIGN(unsigned int) ||
         UIM_MATCH_ALIGN(long) || UIM_MATCH_ALIGN(unsigned long) ||
         UIM_MATCH_ALIGN(long long) || UIM_MATCH_ALIGN(unsigned long long) ||
         UIM_MATCH_ALIGN(wchar_t) || UIM_MATCH_ALIGN(uint_least16_t) ||
         UIM_MATCH_ALIGN(uint_least32_t) || UIM_MATCH_ALIGN(float) ||
         UIM_MATCH_ALIGN(double) || UIM_MATCH_ALIGN(long double) ||
         UIM_MATCH_ALIGN(void *) || UIM_MATCH_ALIGN(max_align_t);
#undef UIM_MATCH_ALIGN
}

static int uim_make_layout(const uim_pool_config_t *config,
                           uim_layout_t *layout) {
  size_t bytes;
  size_t offset;
  size_t backing_alignment = _Alignof(max_align_t);

  if (config->capacity == 0U || config->capacity == SIZE_MAX ||
      config->object_size == 0U ||
      !uim_supported_alignment(config->alignment) ||
      backing_alignment % config->alignment != 0U) {
    return 0;
  }
  if (!uim_round_up(config->object_size, config->alignment, &layout->stride) ||
      !uim_round_up(sizeof(struct uim_pool), _Alignof(size_t), &offset)) {
    return 0;
  }
  layout->next_offset = offset;
  if (!uim_mul_size(config->capacity, sizeof(size_t), &bytes) ||
      !uim_add_size(offset, bytes, &offset) ||
      !uim_round_up(offset, _Alignof(unsigned char), &offset)) {
    return 0;
  }
  layout->allocated_offset = offset;
  if (!uim_add_size(offset, config->capacity, &offset) ||
      !uim_round_up(offset, config->alignment, &offset)) {
    return 0;
  }
  layout->objects_offset = offset;
  if (!uim_mul_size(config->capacity, layout->stride, &bytes) ||
      !uim_add_size(offset, bytes, &layout->total_size)) {
    return 0;
  }
  return 1;
}

static size_t *uim_pool_next_slots(uim_pool_t *pool) {
  return (size_t *)((unsigned char *)pool + pool->next_offset);
}

static unsigned char *uim_pool_allocated(uim_pool_t *pool) {
  return (unsigned char *)pool + pool->allocated_offset;
}

static unsigned char *uim_pool_objects(uim_pool_t *pool) {
  return (unsigned char *)pool + pool->objects_offset;
}

static unsigned char *uim_pool_slot(uim_pool_t *pool, size_t index) {
  return uim_pool_objects(pool) + index * pool->stride;
}

static int uim_pool_validate(const uim_core_t *owner,
                             const uim_pool_t *pool,
                             size_t *out_free_count) {
  const size_t *next_slots;
  const unsigned char *allocated;
  size_t free_count = 0U;
  size_t live_count = 0U;
  size_t i;
  size_t cursor;
  uim_pool_config_t config;
  uim_layout_t layout;

  if (pool == NULL || pool->owner != owner || pool->capacity == 0U ||
      pool->object_size == 0U || pool->live_count > pool->capacity ||
      pool->high_water < pool->live_count ||
      pool->high_water > pool->capacity ||
      !uim_supported_alignment(pool->alignment)) {
    return 0;
  }
  config.capacity = pool->capacity;
  config.object_size = pool->object_size;
  config.alignment = pool->alignment;
  if (!uim_make_layout(&config, &layout) ||
      layout.total_size != pool->request_size || layout.stride != pool->stride ||
      layout.next_offset != pool->next_offset ||
      layout.allocated_offset != pool->allocated_offset ||
      layout.objects_offset != pool->objects_offset) {
    return 0;
  }
  next_slots = (const size_t *)((const unsigned char *)pool + pool->next_offset);
  allocated = (const unsigned char *)pool + pool->allocated_offset;
  for (i = 0U; i < pool->capacity; ++i) {
    if (allocated[i] > 1U) {
      return 0;
    }
    if (allocated[i] != 0U) {
      ++live_count;
    }
  }
  if (live_count != pool->live_count) {
    return 0;
  }
  cursor = pool->free_head;
  while (cursor != UIM_NO_SLOT) {
    if (cursor >= pool->capacity || allocated[cursor] != 0U ||
        free_count >= pool->capacity) {
      return 0;
    }
    ++free_count;
    cursor = next_slots[cursor];
  }
  if (free_count != pool->capacity - live_count) {
    return 0;
  }
  *out_free_count = free_count;
  return 1;
}

static int uim_owner_validate(const uim_core_t *owner,
                              int require_no_live_objects,
                              int *out_contains_all,
                              const uim_pool_t *required_pool) {
  const uim_pool_t *pool = owner->pool_head;
  size_t pool_count = 0U;
  size_t object_count = 0U;
  uint64_t expected_budget;
  uint64_t pool_bytes;
  size_t free_count;
  int found_required = required_pool == NULL;

  if (!uim_size_to_u64(sizeof(*owner), &expected_budget) ||
      owner->budget_used < expected_budget) {
    return 0;
  }
  while (pool != NULL) {
    if (pool_count >= owner->live_pools || pool->next == pool ||
        !uim_pool_validate(owner, pool, &free_count) ||
        !uim_size_to_u64(pool->request_size, &pool_bytes) ||
        pool_bytes > UINT64_MAX - expected_budget ||
        pool->live_count > SIZE_MAX - object_count) {
      return 0;
    }
    expected_budget += pool_bytes;
    object_count += pool->live_count;
    ++pool_count;
    if (pool == required_pool) {
      found_required = 1;
    }
    pool = pool->next;
    (void)free_count;
  }
  if (pool_count != owner->live_pools || object_count != owner->live_objects ||
      owner->high_water_objects < object_count ||
      expected_budget != owner->budget_used ||
      owner->budget_used > owner->allocator.instance_budget_bytes ||
      !found_required ||
      (require_no_live_objects && object_count != 0U)) {
    return 0;
  }
  if (out_contains_all != NULL) {
    *out_contains_all = found_required;
  }
  return 1;
}

static int uim_owner_state_allows_pool(const uim_core_t *owner) {
  return owner->state == UIM_STATE_CREATED || owner->state == UIM_STATE_READY ||
         owner->state == UIM_STATE_RUNNING || owner->state == UIM_STATE_STOPPED;
}

int uim_pool_belongs_to(const uim_pool_t *pool, const uim_core_t *owner) {
  return pool != NULL && owner != NULL && pool->owner == owner;
}

uim_status_t uim_pool_open(uim_core_t *owner,
                           const uim_pool_config_t *config,
                           uim_pool_t **out_pool) {
  uim_layout_t layout;
  uim_pool_t *pool;
  size_t i;
  uint64_t request_bytes;
  uint64_t budget;
  size_t request_alignment = _Alignof(max_align_t);

  if (out_pool == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (*out_pool != NULL) {
    return UIM_ERR_OUTPUT_NOT_EMPTY;
  }
  if (owner == NULL || config == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (owner->state > UIM_STATE_FAILED) {
    return UIM_ERR_INTERNAL;
  }
  if (!uim_owner_state_allows_pool(owner)) {
    return UIM_ERR_INVALID_STATE;
  }
  if (!uim_owner_validate(owner, 0, NULL, NULL)) {
    return UIM_ERR_INTERNAL;
  }
  if (!uim_make_layout(config, &layout)) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (!uim_size_to_u64(layout.total_size, &request_bytes) ||
      owner->budget_used > owner->allocator.instance_budget_bytes) {
    return UIM_ERR_INTERNAL;
  }
  budget = owner->allocator.instance_budget_bytes;
  if (request_bytes > budget - owner->budget_used) {
    return UIM_ERR_BUDGET_EXCEEDED;
  }
  if (owner->live_pools == SIZE_MAX) {
    return UIM_ERR_BUDGET_EXCEEDED;
  }
  pool = (uim_pool_t *)owner->allocator.allocate(owner->allocator.context,
                                                 layout.total_size,
                                                 request_alignment);
  if (pool == NULL) {
    return UIM_ERR_OUT_OF_MEMORY;
  }
  if ((uintptr_t)pool % request_alignment != 0U) {
    owner->allocator.deallocate(owner->allocator.context, pool,
                                layout.total_size, request_alignment);
    return UIM_ERR_INTERNAL;
  }

  memset(pool, 0, layout.total_size);
  pool->owner = owner;
  pool->next = owner->pool_head;
  pool->capacity = config->capacity;
  pool->object_size = config->object_size;
  pool->alignment = config->alignment;
  pool->stride = layout.stride;
  pool->request_size = layout.total_size;
  pool->free_head = 0U;
  pool->next_offset = layout.next_offset;
  pool->allocated_offset = layout.allocated_offset;
  pool->objects_offset = layout.objects_offset;
  for (i = 0U; i < config->capacity; ++i) {
    uim_pool_next_slots(pool)[i] = i + 1U == config->capacity ? UIM_NO_SLOT : i + 1U;
  }
  owner->pool_head = pool;
  ++owner->live_pools;
  owner->budget_used += request_bytes;
  *out_pool = pool;
  return UIM_OK;
}

uim_status_t uim_pool_take(uim_pool_t *pool, void **out_object) {
  size_t index;
  uim_core_t *owner;
  if (out_object == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (*out_object != NULL) {
    return UIM_ERR_OUTPUT_NOT_EMPTY;
  }
  if (pool == NULL || pool->owner == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  owner = pool->owner;
  if (owner->state > UIM_STATE_FAILED) {
    return UIM_ERR_INTERNAL;
  }
  if (pool->free_head == UIM_NO_SLOT) {
    return UIM_ERR_OUT_OF_MEMORY;
  }
  if (owner->live_objects == SIZE_MAX || pool->live_count == SIZE_MAX) {
    return UIM_ERR_BUDGET_EXCEEDED;
  }
  index = pool->free_head;
  if (index >= pool->capacity || uim_pool_allocated(pool)[index] != 0U) {
    return UIM_ERR_INTERNAL;
  }
  pool->free_head = uim_pool_next_slots(pool)[index];
  uim_pool_allocated(pool)[index] = 1U;
  ++pool->live_count;
  ++owner->live_objects;
  if (owner->live_objects > owner->high_water_objects) {
    owner->high_water_objects = owner->live_objects;
  }
  if (pool->live_count > pool->high_water) {
    pool->high_water = pool->live_count;
  }
  memset(uim_pool_slot(pool, index), 0, pool->object_size);
  *out_object = uim_pool_slot(pool, index);
  return UIM_OK;
}

uim_status_t uim_pool_release(uim_pool_t *pool, void **inout_object) {
  size_t i;
  void *object;
  uim_core_t *owner;
  if (pool == NULL || inout_object == NULL || *inout_object == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  owner = pool->owner;
  if (owner == NULL || owner->state > UIM_STATE_FAILED) {
    return UIM_ERR_INTERNAL;
  }
  object = *inout_object;
  for (i = 0U; i < pool->capacity; ++i) {
    if ((void *)uim_pool_slot(pool, i) == object) {
      if (uim_pool_allocated(pool)[i] == 0U) {
        return UIM_ERR_INVALID_ARGUMENT;
      }
      if (pool->live_count == 0U || owner->live_objects == 0U) {
        return UIM_ERR_INTERNAL;
      }
      memset(uim_pool_slot(pool, i), 0, pool->object_size);
      uim_pool_allocated(pool)[i] = 0U;
      uim_pool_next_slots(pool)[i] = pool->free_head;
      pool->free_head = i;
      --pool->live_count;
      --owner->live_objects;
      *inout_object = NULL;
      return UIM_OK;
    }
  }
  return UIM_ERR_INVALID_ARGUMENT;
}

static void uim_unlink_pool(uim_core_t *owner, uim_pool_t *pool) {
  uim_pool_t **link = (uim_pool_t **)&owner->pool_head;
  while (*link != NULL && *link != pool) {
    link = &(*link)->next;
  }
  if (*link == pool) {
    *link = pool->next;
  }
}

uim_status_t uim_pool_close(uim_pool_t **inout_pool) {
  uim_pool_t *pool;
  uim_core_t *owner;
  uim_allocator_v1_t allocator;
  uint64_t request_bytes;
  size_t request_size;
  size_t request_alignment = _Alignof(max_align_t);
  if (inout_pool == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  pool = *inout_pool;
  if (pool == NULL) {
    return UIM_OK;
  }
  owner = pool->owner;
  if (owner == NULL || !uim_owner_validate(owner, 0, NULL, pool)) {
    return UIM_ERR_INTERNAL;
  }
  if (pool->live_count != 0U) {
    return UIM_ERR_BUSY;
  }
  if (!uim_size_to_u64(pool->request_size, &request_bytes)) {
    return UIM_ERR_INTERNAL;
  }
  allocator = owner->allocator;
  request_size = pool->request_size;
  uim_unlink_pool(owner, pool);
  --owner->live_pools;
  owner->budget_used -= request_bytes;
  *inout_pool = NULL;
  allocator.deallocate(allocator.context, pool, request_size, request_alignment);
  return UIM_OK;
}

uim_status_t uim_core_memory_stats(const uim_core_t *owner,
                                   uim_memory_stats_t *out_stats) {
  uim_memory_stats_t stats;
  if (owner == NULL || out_stats == NULL) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (owner->state > UIM_STATE_FAILED) {
    return UIM_ERR_INTERNAL;
  }
  if (!uim_owner_validate(owner, 0, NULL, NULL)) {
    return UIM_ERR_INTERNAL;
  }
  stats.budget_bytes = owner->allocator.instance_budget_bytes;
  stats.committed_bytes = owner->budget_used;
  stats.live_pools = owner->live_pools;
  stats.live_objects = owner->live_objects;
  stats.high_water_objects = owner->high_water_objects;
  *out_stats = stats;
  return UIM_OK;
}

uim_status_t uim_memory_destroy_preflight(const uim_core_t *owner) {
  if (!uim_owner_validate(owner, 0, NULL, NULL)) {
    return UIM_ERR_INTERNAL;
  }
  if (owner->live_objects != 0U) {
    return UIM_ERR_BUSY;
  }
  return UIM_OK;
}

void uim_memory_destroy_all(uim_core_t *owner) {
  while (owner->pool_head != NULL) {
    uim_pool_t *pool = owner->pool_head;
    uim_allocator_v1_t allocator = owner->allocator;
    size_t request_size = pool->request_size;
    size_t request_alignment = _Alignof(max_align_t);
    uint64_t request_bytes = (uint64_t)request_size;
    owner->pool_head = pool->next;
    --owner->live_pools;
    owner->budget_used -= request_bytes;
    allocator.deallocate(allocator.context, pool, request_size,
                         request_alignment);
  }
  owner->live_objects = 0U;
}
