/* Test-only bounded MAC trace. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <stdint.h>
#include <zephyr/sys/atomic.h>
#include <nrf_802154_types.h>
#ifdef C1B_TRACE_WINDOW
extern atomic_t c1b_trace_active;
#endif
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
#ifdef C1B_TRACE_WINDOW
    if (!atomic_get(&c1b_trace_active)) return;
#endif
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

extern bool __real_nrf_802154_cca(void);
bool __wrap_nrf_802154_cca(void)
{
    bool r = __real_nrf_802154_cca();
#ifdef C1B_CCA_HOOKS_ONLY
    if (!r) {
        extern nrf_802154_state_t nrf_802154_state_get(void);
        extern bool nrf_802154_trx_psdu_is_being_received(void);
        uim_c1b_mac_event(8, 0, nrf_802154_state_get(),
                          nrf_802154_trx_psdu_is_being_received(), 0);
    }
#else
    uim_c1b_mac_event(8, r, 0, 0, 0);
#endif
    return r;
}
extern void __real_nrf_802154_cca_done(bool);
void __wrap_nrf_802154_cca_done(bool free_channel)
{
#ifdef C1B_CCA_HOOKS_ONLY
    if (!free_channel) uim_c1b_mac_event(9, 0, 0, 0, 0);
#else
    uim_c1b_mac_event(9, free_channel, 0, 0, 0);
#endif
    __real_nrf_802154_cca_done(free_channel);
}
extern void __real_nrf_802154_cca_failed(nrf_802154_cca_error_t);
void __wrap_nrf_802154_cca_failed(nrf_802154_cca_error_t error)
{
    uim_c1b_mac_event(10, error, 0, 0, 0);
    __real_nrf_802154_cca_failed(error);
}

#ifndef C1B_CAUSAL_OBSERVE
extern bool __real_nrf_802154_transmit_raw(uint8_t *, const nrf_802154_transmit_metadata_t *);
extern nrf_802154_state_t nrf_802154_state_get(void);
extern bool nrf_802154_trx_psdu_is_being_received(void);
bool __wrap_nrf_802154_transmit_raw(uint8_t *data, const nrf_802154_transmit_metadata_t *metadata)
{
    static atomic_t next_attempt;
    int32_t attempt = atomic_inc(&next_attempt) + 1;
    int32_t dsn = data[0] >= 5 && !(data[2] & 1U) ? data[3] : -1;
    nrf_802154_state_t state = nrf_802154_state_get();
    bool receiving = nrf_802154_trx_psdu_is_being_received();
    uim_c1b_mac_event(15, attempt, dsn, data[0], metadata ? metadata->cca : -1);
    bool scheduled = __real_nrf_802154_transmit_raw(data, metadata);
    uim_c1b_mac_event(14, scheduled, state, receiving, attempt);
    return scheduled;
}

#endif
