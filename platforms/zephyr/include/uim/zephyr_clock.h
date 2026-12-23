#ifndef UIM_ZEPHYR_CLOCK_H
#define UIM_ZEPHYR_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct uim_zephyr_clock {
  uint32_t last_tick;
  uint64_t wraps;
  uint64_t epoch;
  bool initialized;
} uim_zephyr_clock_t;

/* Extends a wrapping millisecond counter and rejects small backward jumps. */
bool uim_zephyr_clock_observe(uim_zephyr_clock_t *clock, uint32_t tick_ms,
                              uint64_t epoch, uint64_t *out_ns);

#endif
