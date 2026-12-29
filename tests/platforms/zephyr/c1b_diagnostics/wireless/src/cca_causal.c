/* Test-only observation of the synchronous CCA path. No HAL behavior is changed. */
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>
#include <nrf_802154_core_hooks.h>
#include <nrf_802154_core.h>
#include <nrf_802154_types.h>

#define CAP 1024
struct observation {
    uint32_t cycle;
    int32_t entered, hooks, psdu, result, state, core;
};
static struct observation events[CAP], current;
static atomic_t owner;
static unsigned int count, lost;
static bool observing(void)
{
    return !k_is_in_isr() && atomic_get(&owner) == (atomic_val_t)(uintptr_t)k_current_get();
}
extern nrf_802154_state_t nrf_802154_state_get(void);
extern bool __real_nrf_802154_cca(void);
bool __wrap_nrf_802154_cca(void)
{
    if (k_is_in_isr() || !atomic_cas(&owner, 0, (atomic_val_t)(uintptr_t)k_current_get()))
        return __real_nrf_802154_cca();
    current = (struct observation){.cycle = k_cycle_get_32(), .entered = -1,
        .hooks = -1, .psdu = -1, .core = -1, .state = nrf_802154_state_get()};
    bool r = __real_nrf_802154_cca();
    current.result = r;
    if (count < CAP) events[count++] = current;
    else ++lost;
    atomic_clear(&owner);
    return r;
}
extern bool __real_nrf_802154_critical_section_enter(void);
bool __wrap_nrf_802154_critical_section_enter(void)
{
    bool r = __real_nrf_802154_critical_section_enter();
    if (observing() && current.entered == -1) current.entered = r;
    return r;
}
extern bool __real_nrf_802154_core_hooks_terminate(nrf_802154_term_t, req_originator_t);
bool __wrap_nrf_802154_core_hooks_terminate(nrf_802154_term_t level, req_originator_t origin)
{
    bool r = __real_nrf_802154_core_hooks_terminate(level, origin);
    if (observing() && current.hooks == -1) {
        current.hooks = r;
        current.core = nrf_802154_core_state_get();
    }
    return r;
}
extern bool __real_nrf_802154_trx_psdu_is_being_received(void);
bool __wrap_nrf_802154_trx_psdu_is_being_received(void)
{
    bool r = __real_nrf_802154_trx_psdu_is_being_received();
    if (observing() && current.psdu == -1) current.psdu = r;
    return r;
}
void c1b_cca_causal_dump(void)
{
    printk("C1B_CCA_CAUSAL cap=%u count=%u lost=%u\n", CAP, count, lost);
    for (unsigned int i = 0; i < count; ++i) {
        struct observation e = events[i];
        printk("C1B_CCA i=%u cycle=%u entered=%d hooks=%d psdu=%d result=%d state=%d core=%d\n",
               i, e.cycle, e.entered, e.hooks, e.psdu, e.result, e.state, e.core);
    }
}
