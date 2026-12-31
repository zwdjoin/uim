/* Test-only MAC counters and logarithmic latency histograms. */
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>
#include <nrf_802154_types.h>
#include <errno.h>

#define BINS 24
static atomic_t requests, rejected, busy, no_ack, other, success, final_busy, final_no_ack, final_other;
static atomic_t hist[8][BINS], owner, untracked, unpaired;
static atomic_t request_valid, cca_valid, cca_end_valid, tx_valid, tx_end_valid;
static uint32_t cca_start, tx_start, tx_end, request_start, cca_end;
static void sample(int kind, uint32_t start)
{
    uint32_t cycles = k_cycle_get_32() - start;
    uint64_t us = (uint64_t)cycles * 1000000 / sys_clock_hw_cycles_per_sec();
    unsigned int b = 0;
    while (us > 1 && b < BINS - 1) { us >>= 1; ++b; }
    atomic_inc(&hist[kind][b]);
}
extern bool __real_nrf_802154_transmit_raw(uint8_t *, const nrf_802154_transmit_metadata_t *);
bool __wrap_nrf_802154_transmit_raw(uint8_t *p, const nrf_802154_transmit_metadata_t *m)
{
    atomic_inc(&requests);
    request_start = k_cycle_get_32();
    atomic_set(&request_valid, 1);
    bool r = __real_nrf_802154_transmit_raw(p, m);
    if (!r) { atomic_inc(&rejected); atomic_clear(&request_valid); }
    return r;
}
extern void __real_nrf_802154_notify_transmit_failed(uint8_t *, nrf_802154_tx_error_t,
                                                     const nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmit_failed(uint8_t *p, nrf_802154_tx_error_t err,
                                              const nrf_802154_transmit_done_metadata_t *m)
{
    if (err == NRF_802154_TX_ERROR_BUSY_CHANNEL) atomic_inc(&busy);
    else if (err == NRF_802154_TX_ERROR_NO_ACK || err == NRF_802154_TX_ERROR_INVALID_ACK)
        atomic_inc(&no_ack);
    else atomic_inc(&other);
    __real_nrf_802154_notify_transmit_failed(p, err, m);
}
extern void __real_nrf_802154_trx_transmit_frame_ccastarted(void);
void __wrap_nrf_802154_trx_transmit_frame_ccastarted(void)
{
    if (atomic_cas(&request_valid, 1, 0)) sample(6, request_start);
    else atomic_inc(&unpaired);
    cca_start = k_cycle_get_32();
    atomic_set(&cca_valid, 1);
    __real_nrf_802154_trx_transmit_frame_ccastarted();
}
extern void __real_nrf_802154_trx_transmit_frame_ccaidle(void);
void __wrap_nrf_802154_trx_transmit_frame_ccaidle(void)
{
    if (atomic_cas(&cca_valid, 1, 0)) sample(0, cca_start);
    else atomic_inc(&unpaired);
    cca_end = k_cycle_get_32();
    atomic_set(&cca_end_valid, 1);
    __real_nrf_802154_trx_transmit_frame_ccaidle();
}
extern void __real_nrf_802154_trx_transmit_frame_ccabusy(void);
void __wrap_nrf_802154_trx_transmit_frame_ccabusy(void)
{
    if (atomic_cas(&cca_valid, 1, 0)) sample(0, cca_start);
    else atomic_inc(&unpaired);
    __real_nrf_802154_trx_transmit_frame_ccabusy();
}
extern void __real_nrf_802154_trx_transmit_frame_started(void);
void __wrap_nrf_802154_trx_transmit_frame_started(void)
{
    if (atomic_cas(&cca_end_valid, 1, 0)) sample(7, cca_end);
    else atomic_inc(&unpaired);
    tx_start = k_cycle_get_32();
    atomic_set(&tx_valid, 1);
    __real_nrf_802154_trx_transmit_frame_started();
}
extern void __real_nrf_802154_trx_transmit_frame_transmitted(void);
void __wrap_nrf_802154_trx_transmit_frame_transmitted(void)
{
    if (atomic_cas(&tx_valid, 1, 0)) sample(1, tx_start);
    else atomic_inc(&unpaired);
    tx_end = k_cycle_get_32();
    atomic_set(&tx_end_valid, 1);
    __real_nrf_802154_trx_transmit_frame_transmitted();
}
extern void __real_nrf_802154_trx_receive_ack_received(void);
void __wrap_nrf_802154_trx_receive_ack_received(void)
{
    if (atomic_cas(&tx_end_valid, 1, 0)) sample(2, tx_end);
    else atomic_inc(&unpaired);
    __real_nrf_802154_trx_receive_ack_received();
}
struct timeout_params { uint8_t *frame; };
extern bool __real_nrf_802154_core_ack_timeout_handle(const struct timeout_params *);
bool __wrap_nrf_802154_core_ack_timeout_handle(const struct timeout_params *p)
{
    if (atomic_cas(&tx_end_valid, 1, 0)) sample(2, tx_end);
    else atomic_inc(&unpaired);
    return __real_nrf_802154_core_ack_timeout_handle(p);
}
extern int __real_ieee802154_csma_ca_tx(struct net_if *, struct net_pkt *, struct net_buf *, bool *);
int __wrap_ieee802154_csma_ca_tx(struct net_if *iface, struct net_pkt *pkt,
                                struct net_buf *frag, bool *ack)
{
    atomic_val_t me = (atomic_val_t)(uintptr_t)k_current_get();
    bool tracked = !k_is_in_isr() && atomic_cas(&owner, 0, me);
    if (!tracked) atomic_inc(&untracked);
    uint32_t start = k_cycle_get_32();
    int r = __real_ieee802154_csma_ca_tx(iface, pkt, frag, ack);
    sample(3, start);
    if (tracked) atomic_clear(&owner);
    if (!r) atomic_inc(&success);
    else if (r == -EBUSY) atomic_inc(&final_busy);
    else if (r == -ENOMSG) atomic_inc(&final_no_ack);
    else atomic_inc(&final_other);
    return r;
}
extern int32_t __real_z_impl_k_sleep(k_timeout_t);
int32_t __wrap_z_impl_k_sleep(k_timeout_t t)
{
    bool tracked = !k_is_in_isr() &&
        atomic_get(&owner) == (atomic_val_t)(uintptr_t)k_current_get();
    uint32_t start = k_cycle_get_32();
    int32_t r = __real_z_impl_k_sleep(t);
    if (tracked) sample(4, start);
    return r;
}
extern void __real_z_impl_k_busy_wait(uint32_t);
void __wrap_z_impl_k_busy_wait(uint32_t us)
{
    bool tracked = !k_is_in_isr() &&
        atomic_get(&owner) == (atomic_val_t)(uintptr_t)k_current_get();
    uint32_t start = k_cycle_get_32();
    __real_z_impl_k_busy_wait(us);
    if (tracked) sample(5, start);
}
void c1b_mac_counts_dump(void)
{
    printk("C1B_MAC_COUNTS requests=%ld rejected=%ld busy=%ld no_ack=%ld other=%ld success=%ld final_busy=%ld final_no_ack=%ld final_other=%ld\n",
        (long)atomic_get(&requests), (long)atomic_get(&rejected), (long)atomic_get(&busy),
        (long)atomic_get(&no_ack), (long)atomic_get(&other), (long)atomic_get(&success),
        (long)atomic_get(&final_busy), (long)atomic_get(&final_no_ack), (long)atomic_get(&final_other));
    printk("C1B_MAC_UNTRACKED count=%ld unpaired=%ld\n",
           (long)atomic_get(&untracked), (long)atomic_get(&unpaired));
    for (int k=0;k<8;k++) for (int b=0;b<BINS;b++)
        if (atomic_get(&hist[k][b]))
            printk("C1B_MAC_HIST kind=%d bin=%d count=%ld\n", k,b,(long)atomic_get(&hist[k][b]));
}
