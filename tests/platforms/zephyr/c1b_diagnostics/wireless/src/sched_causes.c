/* Test-only observation of Nordic driver call stages. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/irq.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>
#include <cmsis_core.h>
#include <nrf_802154_const.h>
#include <nrf_802154_core.h>
#include <nrf_802154_core_hooks.h>
#include <nrf_802154_critical_section.h>
#include <nrf_802154_trx.h>

BUILD_ASSERT(!IS_ENABLED(CONFIG_SMP) && !IS_ENABLED(CONFIG_ZERO_LATENCY_IRQS),
             "Scheduler observation requires single-core, maskable IRQs");

extern __typeof__(nrf_802154_core_transmit) __real_nrf_802154_core_transmit;
extern __typeof__(nrf_802154_critical_section_enter) __real_nrf_802154_critical_section_enter;
extern __typeof__(nrf_802154_core_hooks_pre_transmission) __real_nrf_802154_core_hooks_pre_transmission;
extern __typeof__(nrf_802154_core_hooks_terminate) __real_nrf_802154_core_hooks_terminate;
extern __typeof__(nrf_802154_core_hooks_tx_setup) __real_nrf_802154_core_hooks_tx_setup;

struct observation {
    bool entered, entry_ok, pre, pre_ok, terminate, terminate_ok, setup, setup_ok;
    radio_state_t state;
    bool psdu;
};
static struct observation observation;
static k_tid_t owner;
static uint32_t exception;
static bool busy, invalid;
enum { OK, NO_ENTRY, NO_PRE, PRE_FAILED, NO_TERMINATE, TERMINATE_FAILED,
       POST_TERMINATE_REJECT, SETUP_FAILED, OTHER, CONFLICT, INVALID, COUNT };
static atomic_t counts[COUNT];
static atomic_t post_rx, post_psdu, post_tx_ack, post_other;

/* The test target is single-core. Lock only ownership and record updates.
 * Never hold the IRQ lock across a driver call. Conflicting observations
 * invalidate the active sample and are counted separately.
 */
static bool owned(void)
{
    return busy && owner == k_current_get() && exception == __get_IPSR();
}

bool __wrap_nrf_802154_core_transmit(nrf_802154_term_t term, req_originator_t origin,
    uint8_t *frame, nrf_802154_transmit_params_t *params, nrf_802154_notification_func_t notify)
{
    unsigned int key = irq_lock();
    if (busy) {
        /* A different context cannot update the owner's record. */
        if (owned()) { invalid = true; }
        atomic_inc(&counts[CONFLICT]);
        irq_unlock(key);
        return __real_nrf_802154_core_transmit(term, origin, frame, params, notify);
    }
    busy = true;
    invalid = false;
    owner = k_current_get();
    exception = __get_IPSR();
    observation = (struct observation){0};
    irq_unlock(key);

    bool result = __real_nrf_802154_core_transmit(term, origin, frame, params, notify);
    key = irq_lock();
    struct observation obs = observation;
    bool sample_invalid = invalid;
    busy = false;
    owner = NULL;
    irq_unlock(key);
    unsigned int kind = sample_invalid ? INVALID : OK;
    if (!result && !sample_invalid) {
        kind = !obs.entered || !obs.entry_ok ? NO_ENTRY :
               !obs.pre ? NO_PRE : !obs.pre_ok ? PRE_FAILED :
               !obs.terminate ? NO_TERMINATE : !obs.terminate_ok ? TERMINATE_FAILED :
               !obs.setup ? POST_TERMINATE_REJECT : !obs.setup_ok ? SETUP_FAILED : OTHER;
    }
    if (kind == POST_TERMINATE_REJECT) {
        if (obs.state == RADIO_STATE_RX) {
            atomic_inc(&post_rx);
            if (obs.psdu) { atomic_inc(&post_psdu); }
        } else if (obs.state == RADIO_STATE_TX_ACK) {
            atomic_inc(&post_tx_ack);
        } else {
            atomic_inc(&post_other);
        }
    }
    atomic_inc(&counts[kind]);
    return result;
}

bool __wrap_nrf_802154_critical_section_enter(void)
{
    bool result = __real_nrf_802154_critical_section_enter();
    unsigned int key = irq_lock();
    if (owned() && !observation.entered) {
        observation.entered = true;
        observation.entry_ok = result;
    }
    irq_unlock(key);
    return result;
}

bool __wrap_nrf_802154_core_hooks_pre_transmission(uint8_t *frame,
    nrf_802154_transmit_params_t *params, nrf_802154_transmit_failed_notification_t notify)
{
    bool result = __real_nrf_802154_core_hooks_pre_transmission(frame, params, notify);
    unsigned int key = irq_lock();
    if (owned()) { observation.pre = true; observation.pre_ok = result; }
    irq_unlock(key);
    return result;
}

bool __wrap_nrf_802154_core_hooks_terminate(nrf_802154_term_t term, req_originator_t origin)
{
    bool result = __real_nrf_802154_core_hooks_terminate(term, origin);
    unsigned int key = irq_lock();
    if (owned()) {
        observation.terminate = true;
        observation.terminate_ok = result;
        observation.state = nrf_802154_core_state_get();
        observation.psdu = observation.state == RADIO_STATE_RX &&
                           nrf_802154_trx_psdu_is_being_received();
    }
    irq_unlock(key);
    return result;
}

bool __wrap_nrf_802154_core_hooks_tx_setup(uint8_t *frame,
    nrf_802154_transmit_params_t *params, nrf_802154_transmit_failed_notification_t notify)
{
    bool result = __real_nrf_802154_core_hooks_tx_setup(frame, params, notify);
    unsigned int key = irq_lock();
    if (owned()) { observation.setup = true; observation.setup_ok = result; }
    irq_unlock(key);
    return result;
}

void c1b_sched_causes_dump(void)
{
    printk("C1B_SCHED_POST rx=%d psdu=%d tx_ack=%d other=%d\n",
           (int)atomic_get(&post_rx), (int)atomic_get(&post_psdu),
           (int)atomic_get(&post_tx_ack), (int)atomic_get(&post_other));
    printk("C1B_SCHED_CAUSES ok=%d no_entry=%d no_pre=%d pre_failed=%d "
           "no_terminate=%d terminate_failed=%d post_terminate_reject=%d setup_failed=%d other=%d conflict=%d invalid=%d\n",
           (int)atomic_get(&counts[OK]), (int)atomic_get(&counts[NO_ENTRY]),
           (int)atomic_get(&counts[NO_PRE]), (int)atomic_get(&counts[PRE_FAILED]),
           (int)atomic_get(&counts[NO_TERMINATE]), (int)atomic_get(&counts[TERMINATE_FAILED]),
           (int)atomic_get(&counts[POST_TERMINATE_REJECT]), (int)atomic_get(&counts[SETUP_FAILED]),
           (int)atomic_get(&counts[OTHER]), (int)atomic_get(&counts[CONFLICT]),
           (int)atomic_get(&counts[INVALID]));
}
