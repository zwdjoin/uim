/* Test-only bounded MAC trace. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <stdint.h>
#define CAP 768
struct event {
    uint32_t cycle, thread, kind;
    int32_t a, b, c, d;
};
static struct event events[CAP];
static struct k_spinlock lock;
static unsigned int count, lost, peak;
static bool frozen;
void uim_c1b_mac_event(uint32_t kind, int32_t a, int32_t b, int32_t c, int32_t d)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (!frozen) {
        if (count == CAP) ++lost;
        else {
            events[count++] = (struct event){k_cycle_get_32(), (uintptr_t)k_current_get(),
                                            kind, a, b, c, d};
            if (count > peak) peak = count;
        }
    }
    k_spin_unlock(&lock, key);
}
void c1b_mac_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock); frozen = true; k_spin_unlock(&lock, key);
    printk("C1B_MAC_BEGIN capacity=%u peak=%u count=%u lost=%u\n", CAP, peak, count, lost);
    for (unsigned int i = 0; i < count; ++i) {
        struct event *e = &events[i];
        printk("C1B_MAC i=%u cycle=%u thread=%u kind=%u a=%d b=%d c=%d d=%d\n",
               i, e->cycle, e->thread, e->kind, e->a, e->b, e->c, e->d);
    }
    printk("C1B_MAC_END count=%u lost=%u\n", count, lost);
}
