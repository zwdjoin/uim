/* Observation-only linker wrappers for the pinned Nordic HAL. No driver
 * source is patched. Event storage is fixed and safe for ISR callers. */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <nrf.h>
#include <nrf_802154_types.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef C1B_TRACE_WINDOW
#include <zephyr/sys/atomic.h>
extern atomic_t c1b_trace_active;
#endif
#define CAP 1024
struct event {
    uint32_t cycle, attempt, state, cca_sequence, frequency_mhz, irq_mask, radio_events, in_isr;
    int32_t kind, result;
    uint32_t hash;
    uint8_t len, captured, bytes[32];
};
static struct event events[CAP];
static struct k_spinlock lock;
static uint32_t count, lost, attempt, channel;
static k_tid_t csma_thread;
static bool frozen;
static void record(int kind, int result, const uint8_t *frame, bool new_attempt)
{
#ifdef C1B_TRACE_WINDOW
    if (!atomic_get(&c1b_trace_active)) return;
#endif
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (frozen) { k_spin_unlock(&lock, key); return; }
    if (new_attempt) ++attempt;
    if (count == CAP) ++lost;
    else {
        struct event *e = &events[count++];
        e->cycle = k_cycle_get_32(); e->attempt = attempt; e->cca_sequence = channel; e->frequency_mhz = 2400U + NRF_RADIO->FREQUENCY;
        e->state = NRF_RADIO->STATE; e->kind = kind; e->result = result;
        e->irq_mask = NRF_RADIO->INTENSET;
        e->radio_events = (!!NRF_RADIO->EVENTS_READY) | ((!!NRF_RADIO->EVENTS_ADDRESS) << 1) |
            ((!!NRF_RADIO->EVENTS_END) << 2) | ((!!NRF_RADIO->EVENTS_DISABLED) << 3) |
            ((!!NRF_RADIO->EVENTS_TXREADY) << 4) | ((!!NRF_RADIO->EVENTS_RXREADY) << 5);
        e->in_isr = k_is_in_isr();
        if (frame && frame[0] >= 2 && frame[0] <= 127) {
            e->len = (unsigned int)frame[0] - 2U;
            e->captured = MIN(e->len, sizeof(e->bytes));
            memcpy(e->bytes, frame + 1, e->captured);
            uint32_t h = 2166136261U;
            for (unsigned int i = 0; i < e->len; ++i) h = (h ^ frame[i + 1]) * 16777619U;
            e->hash = h;
        }
    }
    k_spin_unlock(&lock, key);
}
extern uint8_t *__real_nrf_802154_ack_generator_create(const void *);
uint8_t *__wrap_nrf_802154_ack_generator_create(const void *p)
{
    /* The parser's first member is the frame pointer. At early ACK creation
     * only the header is valid, so record the DSN separately, without
     * hashing unreceived payload.
     */
    const uint8_t *frame = NULL;
    if (p) memcpy(&frame, p, sizeof(frame));
    int dsn = frame && frame[0] >= 5 && !(frame[2] & 1U) ? frame[3] : -1;
    record(27, dsn, NULL, false);
    uint8_t *r = __real_nrf_802154_ack_generator_create(p);
    record(1, r != NULL, r, false); return r;
}
extern bool __real_nrf_802154_trx_transmit_ack(const void *, uint32_t);
bool __wrap_nrf_802154_trx_transmit_ack(const void *p, uint32_t delay)
{
    record(2, 0, p, false);
    bool r = __real_nrf_802154_trx_transmit_ack(p, delay);
    record(3, r, p, false); return r;
}
#define VOID_HOOK(name, kind) \
extern void __real_##name(void); \
void __wrap_##name(void) { record(kind, 0, NULL, false); __real_##name(); }
VOID_HOOK(nrf_802154_trx_transmit_ack_started, 4)
VOID_HOOK(nrf_802154_trx_transmit_frame_started, 20)
VOID_HOOK(nrf_802154_trx_transmit_frame_transmitted, 21)
VOID_HOOK(nrf_802154_trx_transmit_ack_transmitted, 5)
VOID_HOOK(nrf_802154_trx_transmit_frame_ccaidle, 6)
VOID_HOOK(nrf_802154_trx_transmit_frame_ccabusy, 7)
VOID_HOOK(nrf_802154_trx_receive_ack_started, 8)
VOID_HOOK(nrf_802154_trx_receive_ack_received, 9)
VOID_HOOK(nrf_802154_trx_receive_ack_crcerror, 10)
extern void __real_nrf_802154_notify_received(uint8_t *, int8_t, uint8_t);
void __wrap_nrf_802154_notify_received(uint8_t *frame, int8_t power, uint8_t lqi)
{
    ARG_UNUSED(power);
    ARG_UNUSED(lqi);
    record(22, 0, frame, false);
    __real_nrf_802154_notify_received(frame, power, lqi);
}
extern void __real_nrf_802154_trx_transmit_frame(const void *, int, uint8_t, const void *, int);
void __wrap_nrf_802154_trx_transmit_frame(const void *p, int mode, uint8_t cca,
                                         const void *power, int mask)
{
    record(11, cca, p, false);
    record(23, 0, p, false);
    __real_nrf_802154_trx_transmit_frame(p, mode, cca, power, mask);
    record(24, 0, p, false);
}
struct timeout_params { uint8_t *frame; };
extern bool __real_nrf_802154_core_ack_timeout_handle(const struct timeout_params *);
bool __wrap_nrf_802154_core_ack_timeout_handle(const struct timeout_params *p)
{
    record(12, 0, p ? p->frame : NULL, false);
    return __real_nrf_802154_core_ack_timeout_handle(p);
}
extern void __real_nrf_802154_notify_transmitted(uint8_t *, nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmitted(uint8_t *frame, nrf_802154_transmit_done_metadata_t *m)
{
    record(13, 0, frame, false);
    if (m && m->data.transmitted.p_ack) record(14, 0, m->data.transmitted.p_ack, false);
    __real_nrf_802154_notify_transmitted(frame, m);
}
extern void __real_nrf_802154_notify_transmit_failed(uint8_t *, int,
                                  const nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmit_failed(uint8_t *frame, int error,
                                  const nrf_802154_transmit_done_metadata_t *m)
{
    record(15, error, frame, false);
    __real_nrf_802154_notify_transmit_failed(frame, error, m);
}
extern void __real_nrf_802154_notify_cca(bool);
void __wrap_nrf_802154_notify_cca(bool free_channel)
{
    record(16, free_channel, NULL, false);
    __real_nrf_802154_notify_cca(free_channel);
}
struct net_if;
extern int __real_ieee802154_wait_for_clear_channel(struct net_if *);
int __wrap_ieee802154_wait_for_clear_channel(struct net_if *iface)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    ++channel; csma_thread = k_current_get();
    k_spin_unlock(&lock, key);
    record(17, 0, NULL, false);
    int r = __real_ieee802154_wait_for_clear_channel(iface);
    record(18, r, NULL, false);
    key = k_spin_lock(&lock); csma_thread = NULL; k_spin_unlock(&lock, key);
    return r;
}
extern void __real_z_impl_k_busy_wait(uint32_t);
void __wrap_z_impl_k_busy_wait(uint32_t us)
{
    if (csma_thread == k_current_get() && !k_is_in_isr())
        record(19, us, NULL, false);
    __real_z_impl_k_busy_wait(us);
}
void c1b_radio_freeze(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    frozen = true;
    k_spin_unlock(&lock, key);
}
void c1b_radio_dump(void)
{
    c1b_radio_freeze();
    int rc = 0;
    printk("C1B_RADIO_BEGIN capacity=%u count=%u dropped=%u rc=%d\n", CAP, count, lost, rc);
    for (uint32_t i = 0; i < count; ++i) {
        struct event *e = &events[i];
        printk("C1B_RADIO i=%u cycle=%u attempt=%u cca_sequence=%u frequency_mhz=%u state=%u kind=%d event=%s result=%d bytes=",
               i, e->cycle, e->attempt, e->cca_sequence, e->frequency_mhz, e->state, e->kind,
               e->kind == 11 ? "TX_REQUEST" : e->kind == 20 ? "TX_START" :
               e->kind == 21 ? "TX_FRAME_COMPLETE" : e->kind == 12 ? "ACK_TIMEOUT" :
               e->kind == 13 ? "TX_SUCCESS" : e->kind == 14 ? "ACK_RX_COMPLETE" :
               e->kind == 15 ? "TX_ERROR" : e->kind == 1 ? (e->result ? "ACK_GENERATED" : "ACK_CREATE_NO_FRAME") :
               e->kind == 2 ? "ACK_SUBMIT" : e->kind == 3 ? "ACK_ARM_RETURN" :
               e->kind == 4 ? "ACK_TX_START" : e->kind == 5 ? "ACK_TX_COMPLETE" :
               e->kind == 8 ? "ACK_RX_START" : e->kind == 9 ? "ACK_RX_CALLBACK" :
               e->kind == 10 ? "ACK_REJECTED_CRC" : e->kind == 16 ? "CCA_RESULT" :
               e->kind == 17 ? "BACKOFF_START" : e->kind == 18 ? "CCA_END" :
               e->kind == 19 ? "BACKOFF_WAIT" : e->kind == 6 ? "CCA_IDLE_HOOK" :
               e->kind == 7 ? "CCA_BUSY_HOOK" : e->kind == 22 ? "MAC_RX_FRAME" :
               e->kind == 23 ? "TX_ARM_CALL" : e->kind == 24 ? "TX_ARM_RETURN" : e->kind == 25 ? "RAW_TX_REQUEST" :
               e->kind == 26 ? "RAW_TX_SCHEDULED" : e->kind == 27 ? "ACK_CREATE_INPUT_DSN" : "RADIO_EVENT", e->result);
        for (uint32_t j = 0; j < e->captured; ++j) printk("%02x", e->bytes[j]);
        printk(" len=%u hash=%u irq=%u radio_events=%u isr=%u\n",
               e->len, e->hash, e->irq_mask, e->radio_events, e->in_isr);
    }
    printk("C1B_RADIO_END count=%u dropped=%u\n", count, lost);
}
#ifndef C1B_COMBINED
extern int __real_main(void);
int __wrap_main(void)
{
    int rc = __real_main();
    k_sleep(K_SECONDS(4));
    c1b_radio_dump();
    return rc;
}
#endif

/* One nRF5 TX is outstanding at a time. A rejected request never reaches
 * the radio TX hook; the request ID still appears in both records.
 */
extern bool __real_nrf_802154_transmit_raw(uint8_t *, const nrf_802154_transmit_metadata_t *);
bool __wrap_nrf_802154_transmit_raw(uint8_t *frame, const nrf_802154_transmit_metadata_t *meta)
{
    record(25, meta ? meta->cca : -1, frame, true);
    bool scheduled = __real_nrf_802154_transmit_raw(frame, meta);
    record(26, scheduled, frame, false);
    return scheduled;
}
