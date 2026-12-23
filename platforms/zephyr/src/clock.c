#include <uim/zephyr_clock.h>

#include <limits.h>
#include <stddef.h>

bool uim_zephyr_clock_observe(uim_zephyr_clock_t *clock, uint32_t tick_ms,
                              uint64_t epoch, uint64_t *out_ns) {
  uint64_t extended;
  if (clock == NULL || out_ns == NULL || epoch == 0U) return false;
  if (!clock->initialized || clock->epoch != epoch) {
    clock->last_tick = tick_ms;
    clock->wraps = 0U;
    clock->epoch = epoch;
    clock->initialized = true;
  } else if (tick_ms < clock->last_tick) {
    const uint32_t backwards = clock->last_tick - tick_ms;
    if (backwards <= UINT32_C(0x80000000)) return false;
    if (clock->wraps == UINT64_MAX) return false;
    clock->wraps++;
  }
  clock->last_tick = tick_ms;
  if (clock->wraps > (UINT64_MAX >> 32)) return false;
  extended = (clock->wraps << 32) | tick_ms;
  if (extended > UINT64_MAX / UINT64_C(1000000)) return false;
  *out_ns = extended * UINT64_C(1000000);
  return true;
}
