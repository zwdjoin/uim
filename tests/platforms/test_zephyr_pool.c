#include <uim/zephyr_pool.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
  _Alignas(16) uint8_t region[64];
  uim_zephyr_pool_record_t records[2];
  uim_zephyr_pool_t pool;
  uim_zephyr_pool_stats_t stats;
  void *a;
  void *b;
  uim_zephyr_pool_init(&pool, region, sizeof(region), records, 2U);
  a = uim_zephyr_pool_alloc(&pool, 16U, 16U);
  b = uim_zephyr_pool_alloc(&pool, 48U, 16U);
  assert(a == region && b == region + 16U);
  assert(uim_zephyr_pool_alloc(&pool, 1U, 16U) == NULL);
  assert(uim_zephyr_pool_alloc(&pool, 1U, 3U) == NULL);
  assert(!uim_zephyr_pool_free(&pool, a, 15U, 16U));
  assert(uim_zephyr_pool_free(&pool, b, 48U, 16U));
  assert(uim_zephyr_pool_free(&pool, a, 16U, 16U));
  assert(!uim_zephyr_pool_free(&pool, a, 16U, 16U));
  assert(uim_zephyr_pool_alloc(&pool, 64U, 16U) == region);
  uim_zephyr_pool_get_stats(&pool, &stats);
  assert(stats.capacity_bytes == 64U && stats.committed_bytes == 64U);
  assert(stats.peak_bytes == 64U && stats.peak_allocation_count == 2U);
  assert(stats.failed_allocations == 2U);
  assert(uim_zephyr_pool_free(&pool, region, 64U, 16U));
  uim_zephyr_pool_get_stats(&pool, &stats);
  assert(stats.committed_bytes == 0U && stats.allocation_count == 0U);
  assert(uim_zephyr_pool_alloc(&pool, SIZE_MAX, 16U) == NULL);
  puts("Zephyr static pool tests passed");
  return 0;
}
