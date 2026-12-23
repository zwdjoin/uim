#include <stdbool.h>
#include <stdint.h>

#include <zephyr/irq.h>
#include <zephyr/sys/barrier.h>

/*
 * GCC emits these helpers for relaxed 64-bit C11 atomics on Cortex-M4. The
 * target is single-core and the only current Core use is a process identity
 * counter, so serializing the load/CAS with local IRQ masking preserves its
 * uniqueness contract without changing Core code or public behavior.
 */
uint64_t __atomic_load_8(const volatile void *object, int memory_order) {
  const volatile uint64_t *value = object;
  unsigned int key;
  uint64_t result;

  (void)memory_order;
  key = irq_lock();
  barrier_dmem_fence_full();
  result = *value;
  barrier_dmem_fence_full();
  irq_unlock(key);
  return result;
}

bool __atomic_compare_exchange_8(volatile void *object, void *expected,
                                 uint64_t desired, bool weak,
                                 int success_order, int failure_order) {
  volatile uint64_t *value = object;
  uint64_t *expected_value = expected;
  unsigned int key;
  bool exchanged;

  (void)weak;
  (void)success_order;
  (void)failure_order;
  key = irq_lock();
  barrier_dmem_fence_full();
  if (*value == *expected_value) {
    *value = desired;
    exchanged = true;
  } else {
    *expected_value = *value;
    exchanged = false;
  }
  barrier_dmem_fence_full();
  irq_unlock(key);
  return exchanged;
}
