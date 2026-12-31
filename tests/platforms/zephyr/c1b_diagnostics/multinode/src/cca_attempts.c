/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <string.h>

#define CAP 2048
struct attempt {
    uint32_t start, end;
    uint16_t length;
    uint8_t header[16], header_len, busy, rejected, be;
    int result;
    uint32_t backoff_cycles;
    uint8_t slots;
};
static struct attempt events[CAP];
static struct k_spinlock lock;
static unsigned int count, lost;

void c1b_cca_attempt(const uint8_t *header, size_t header_len, size_t frame_len,
                     unsigned int busy, unsigned int rejected, unsigned int be,
                     uint32_t start, uint32_t end, int result, unsigned int slots,
                     uint32_t backoff_cycles)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (count < CAP) {
        struct attempt *e = &events[count++];
        e->start = start; e->end = end; e->length = frame_len;
        e->header_len = MIN(header_len, sizeof(e->header));
        memcpy(e->header, header, e->header_len);
        e->slots = slots; e->backoff_cycles = backoff_cycles;
        e->busy = busy; e->rejected = rejected; e->be = be; e->result = result;
    } else {
        ++lost;
    }
    k_spin_unlock(&lock, key);
}

/* Called after the observation window; later events are outside the snapshot. */
void c1b_cca_attempt_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned int n = count, dropped = lost;
    k_spin_unlock(&lock, key);
    printk("C1B_CCA_ATTEMPTS cap=%u count=%u lost=%u hz=%u\n",
           CAP, n, dropped, sys_clock_hw_cycles_per_sec());
    for (unsigned int i = 0; i < n; ++i) {
        struct attempt *e = &events[i];
        printk("C1B_CCA_ATTEMPT i=%u start=%u end=%u len=%u busy=%u rejected=%u be=%u rc=%d slots=%u backoff=%u header=",
               i, e->start, e->end, e->length, e->busy, e->rejected, e->be, e->result, e->slots, e->backoff_cycles);
        for (unsigned int j = 0; j < e->header_len; ++j) printk("%02x", e->header[j]);
        printk("\n");
    }
}
