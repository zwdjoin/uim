#include <uim/zephyr_clock.h>

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
  uim_zephyr_clock_t clock = {0};
  uint64_t now = 0U;
  assert(uim_zephyr_clock_observe(&clock, UINT32_MAX - 1U, 1U, &now));
  assert(uim_zephyr_clock_observe(&clock, 0U, 1U, &now));
  assert(uim_zephyr_clock_observe(&clock, 0U, 1U, &now));
  assert(now == (UINT64_C(1) << 32) * UINT64_C(1000000));
  assert(uim_zephyr_clock_observe(&clock, 1U, 1U, &now));
  assert(!uim_zephyr_clock_observe(&clock, 0U, 1U, &now));
  assert(uim_zephyr_clock_observe(&clock, 5U, 2U, &now));
  assert(now == UINT64_C(5000000));
  puts("Zephyr clock extension tests passed");
  return 0;
}
