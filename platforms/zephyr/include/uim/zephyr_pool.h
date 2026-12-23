#ifndef UIM_ZEPHYR_POOL_H
#define UIM_ZEPHYR_POOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct uim_zephyr_pool_stats {
  size_t capacity_bytes;
  /* Requested live payload bytes; alignment gaps and metadata are excluded. */
  size_t committed_bytes;
  /* Peak requested live payload bytes; linker RAM totals include all overhead. */
  size_t peak_bytes;
  size_t allocation_count;
  size_t peak_allocation_count;
  size_t failed_allocations;
} uim_zephyr_pool_stats_t;

typedef struct uim_zephyr_pool_record {
  void *ptr;
  size_t size;
  size_t alignment;
  bool active;
} uim_zephyr_pool_record_t;

typedef struct uim_zephyr_pool {
  uint8_t *region;
  size_t capacity;
  size_t max_allocations;
  size_t committed;
  size_t peak;
  size_t allocations;
  size_t peak_allocations;
  size_t failed;
  uim_zephyr_pool_record_t *records;
} uim_zephyr_pool_t;

void uim_zephyr_pool_init(uim_zephyr_pool_t *pool, void *region,
                          size_t capacity, void *records,
                          size_t max_allocations);
void *uim_zephyr_pool_alloc(uim_zephyr_pool_t *pool, size_t size,
                            size_t alignment);
bool uim_zephyr_pool_free(uim_zephyr_pool_t *pool, void *ptr, size_t size,
                          size_t alignment);
void uim_zephyr_pool_get_stats(const uim_zephyr_pool_t *pool,
                               uim_zephyr_pool_stats_t *out);

#endif
