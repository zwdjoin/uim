#include <uim/zephyr_pool.h>

#include <stdint.h>
#include <string.h>

static int power_of_two(size_t value) {
  return value != 0U && (value & (value - 1U)) == 0U;
}

void uim_zephyr_pool_init(uim_zephyr_pool_t *pool, void *region,
                          size_t capacity, void *records,
                          size_t max_allocations) {
  if (pool == NULL) return;
  memset(pool, 0, sizeof(*pool));
  if (region == NULL || records == NULL || capacity == 0U ||
      max_allocations == 0U ||
      max_allocations > SIZE_MAX / sizeof(uim_zephyr_pool_record_t) ||
      capacity > UINTPTR_MAX - (uintptr_t)region) return;
  pool->region = (uint8_t *)region;
  pool->capacity = capacity;
  pool->records = records;
  pool->max_allocations = max_allocations;
  if (records != NULL && max_allocations != 0U)
    memset(records, 0, max_allocations * sizeof(uim_zephyr_pool_record_t));
}

void *uim_zephyr_pool_alloc(uim_zephyr_pool_t *pool, size_t size,
                            size_t alignment) {
  size_t i, j, offset;
  void *ptr = NULL;
  uim_zephyr_pool_record_t *records;
  if (pool == NULL || pool->region == NULL || pool->records == NULL ||
      size == 0U || !power_of_two(alignment) || pool->allocations >= pool->max_allocations) {
    if (pool != NULL) pool->failed++;
    return NULL;
  }
  if (size > pool->capacity) {
    pool->failed++;
    return NULL;
  }
  records = pool->records;
  /* Bounded first-fit search. A candidate is accepted only if its complete
   * range is disjoint from every live allocation; freed spans are reusable. */
  for (offset = 0U; offset <= pool->capacity - size; ++offset) {
    uintptr_t address = (uintptr_t)(pool->region + offset);
    int collision = 0;
    if ((address & (alignment - 1U)) != 0U) continue;
    for (j = 0U; j < pool->max_allocations; ++j) {
      if (records[j].active) {
        uintptr_t lo = (uintptr_t)records[j].ptr;
        uintptr_t hi = lo + records[j].size;
        uintptr_t candidate_hi = address + size;
        if (address < hi && lo < candidate_hi) {
          collision = 1;
          break;
        }
      }
    }
    if (!collision) {
      ptr = (void *)address;
      break;
    }
  }
  if (ptr == NULL) { pool->failed++; return NULL; }
  for (i = 0U; i < pool->max_allocations; ++i) {
    if (!records[i].active) {
      records[i].ptr = ptr;
      records[i].size = size;
      records[i].alignment = alignment;
      records[i].active = true;
      if (pool->committed > pool->capacity - size) {
        records[i].active = false;
        pool->failed++;
        return NULL;
      }
      pool->committed += size;
      pool->allocations++;
      if (pool->committed > pool->peak) pool->peak = pool->committed;
      if (pool->allocations > pool->peak_allocations)
        pool->peak_allocations = pool->allocations;
      return ptr;
    }
  }
  pool->failed++;
  return NULL;
}

bool uim_zephyr_pool_free(uim_zephyr_pool_t *pool, void *ptr, size_t size,
                          size_t alignment) {
  size_t i;
  uim_zephyr_pool_record_t *records;
  if (pool == NULL || ptr == NULL || pool->records == NULL) return false;
  records = pool->records;
  for (i = 0U; i < pool->max_allocations; ++i) {
    if (records[i].active && records[i].ptr == ptr) {
      if (records[i].size != size || records[i].alignment != alignment ||
          pool->committed < records[i].size) return false;
      records[i].active = false;
      pool->committed -= records[i].size;
      pool->allocations--;
      return true;
    }
  }
  return false;
}

void uim_zephyr_pool_get_stats(const uim_zephyr_pool_t *pool,
                               uim_zephyr_pool_stats_t *out) {
  if (pool == NULL || out == NULL) return;
  out->capacity_bytes = pool->capacity;
  out->committed_bytes = pool->committed;
  out->peak_bytes = pool->peak;
  out->allocation_count = pool->allocations;
  out->peak_allocation_count = pool->peak_allocations;
  out->failed_allocations = pool->failed;
}
