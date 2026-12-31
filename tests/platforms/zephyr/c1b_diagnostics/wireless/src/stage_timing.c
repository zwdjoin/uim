/* Test-only MAC stage timing. Local attempt IDs are not Core message IDs. */
#include <zephyr/kernel.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_core.h>
#include <zephyr/sys/printk.h>
#include <nrf_802154_types.h>
#include <string.h>
#include <zephyr/sys/atomic.h>
/* Timer announcements are a lower bound on timer interrupts, not IRQ counts. */
static atomic_t timer_announcements;
extern void __real_sys_clock_announce(int32_t);
void __wrap_sys_clock_announce(int32_t ticks)
{
    atomic_inc(&timer_announcements);
    __real_sys_clock_announce(ticks);
}

#define CAP 4096
struct event { uint32_t cycle, id; int32_t kind, value; };
static struct event events[CAP];
static struct k_spinlock lock;
static uint32_t count, lost, access_id, attempt_id, cca_id;
static k_tid_t access_thread;
static void record(int kind, uint32_t id, int value)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (count < CAP) events[count++] = (struct event){k_cycle_get_32(), id, kind, value};
    else ++lost;
    k_spin_unlock(&lock, key);
}
struct net_if;
extern int __real_ieee802154_wait_for_clear_channel(struct net_if *);
int __wrap_ieee802154_wait_for_clear_channel(struct net_if *iface)
{
    uint32_t id = ++access_id;
    access_thread = k_current_get();
    record(1, id, 0);
    int r = __real_ieee802154_wait_for_clear_channel(iface);
    record(2, id, r);
    access_thread = NULL;
    return r;
}
#ifdef C1B_BACKOFF_RANDOM
extern void __real_z_impl_sys_rand_get(void *, size_t);
void __wrap_z_impl_sys_rand_get(void *buf, size_t len)
{
    __real_z_impl_sys_rand_get(buf, len);
    if (len == sizeof(uint32_t) && !k_is_in_isr() && access_thread == k_current_get()) {
        uint32_t draw;
        memcpy(&draw, buf, sizeof(draw));
        record(19, access_id, (int32_t)draw);
    }
}
#endif
extern int32_t __real_z_impl_k_sleep(k_timeout_t);
int32_t __wrap_z_impl_k_sleep(k_timeout_t t)
{
    bool track = !k_is_in_isr() && access_thread == k_current_get();
    uint32_t id = access_id;
    if (track) record(3, id, t.ticks);
    int32_t r = __real_z_impl_k_sleep(t);
    if (track) record(4, id, r);
    return r;
}
extern void __real_z_impl_k_busy_wait(uint32_t);
void __wrap_z_impl_k_busy_wait(uint32_t us)
{
    bool track = !k_is_in_isr() && access_thread == k_current_get();
    uint32_t id = access_id;
    if (track) record(5, id, us);
    __real_z_impl_k_busy_wait(us);
    if (track) record(6, id, 0);
}
extern bool __real_nrf_802154_cca(void);
bool __wrap_nrf_802154_cca(void)
{
    uint32_t id = ++cca_id;
    record(7, id, 0);
    bool r = __real_nrf_802154_cca();
    record(8, id, r);
    return r;
}
extern void __real_nrf_802154_cca_done(bool);
void __wrap_nrf_802154_cca_done(bool free_channel)
{
    record(9, cca_id, free_channel);
    __real_nrf_802154_cca_done(free_channel);
}
extern void __real_nrf_802154_cca_failed(nrf_802154_cca_error_t);
void __wrap_nrf_802154_cca_failed(nrf_802154_cca_error_t error)
{
    record(10, cca_id, error);
    __real_nrf_802154_cca_failed(error);
}
#ifdef C1B_PACKET_STAGE
static uint32_t frame_hash(const uint8_t *frame)
{
    if (!frame || frame[0] < 5 || frame[0] > 127) return 0;
    uint32_t h = 2166136261U;
    for (unsigned int i = 1; i <= frame[0] - 2U; ++i) h = (h ^ frame[i]) * 16777619U;
    return h;
}
extern void __real_nrf_802154_notify_transmitted(uint8_t *, nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmitted(uint8_t *p, nrf_802154_transmit_done_metadata_t *m)
{
    record(21, frame_hash(p), 0);
    __real_nrf_802154_notify_transmitted(p, m);
}
extern void __real_nrf_802154_notify_transmit_failed(uint8_t *, nrf_802154_tx_error_t,
                                                     const nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmit_failed(uint8_t *p, nrf_802154_tx_error_t err,
                                              const nrf_802154_transmit_done_metadata_t *m)
{
    record(20, frame_hash(p), err);
    __real_nrf_802154_notify_transmit_failed(p, err, m);
}
extern void __real_nrf_802154_notify_received(uint8_t *, int8_t, uint8_t);
void __wrap_nrf_802154_notify_received(uint8_t *p, int8_t power, uint8_t lqi)
{
    record(22, frame_hash(p), 0);
    __real_nrf_802154_notify_received(p, power, lqi);
}
#endif
extern bool __real_nrf_802154_transmit_raw(uint8_t *, const nrf_802154_transmit_metadata_t *);
bool __wrap_nrf_802154_transmit_raw(uint8_t *frame, const nrf_802154_transmit_metadata_t *m)
{
    uint32_t id = ++attempt_id;
    int dsn = frame && frame[0] >= 5 && !(frame[2] & 1) ? frame[3] : -1;
    record(11, id, dsn);
#ifdef C1B_PACKET_STAGE
    record(23, frame_hash(frame), id);
#endif
    bool r = __real_nrf_802154_transmit_raw(frame, m);
    record(12, id, r);
    return r;
}
#define HOOK(name, kind) \
extern void __real_##name(void); \
void __wrap_##name(void) { record(kind, attempt_id, 0); __real_##name(); }
HOOK(nrf_802154_trx_transmit_frame_started, 13)
HOOK(nrf_802154_trx_transmit_frame_transmitted, 14)
HOOK(nrf_802154_trx_receive_ack_received, 15)
struct timeout_params { uint8_t *frame; };
extern bool __real_nrf_802154_core_ack_timeout_handle(const struct timeout_params *);
bool __wrap_nrf_802154_core_ack_timeout_handle(const struct timeout_params *p)
{
    record(16, attempt_id, 0);
    return __real_nrf_802154_core_ack_timeout_handle(p);
}
extern enum net_verdict __real_ieee802154_6lo_reassemble(struct net_pkt *);
enum net_verdict __wrap_ieee802154_6lo_reassemble(struct net_pkt *pkt)
{
    int tag = -1;
    if (pkt && pkt->buffer && pkt->buffer->len >= 4) {
        const uint8_t *p = pkt->buffer->data;
        if ((p[0] & 0xf8) == 0xc0 || (p[0] & 0xf8) == 0xe0)
            tag = (p[2] << 8) | p[3];
    }
    record(17, tag, 0);
    enum net_verdict r = __real_ieee802154_6lo_reassemble(pkt);
    record(18, tag, r);
    return r;
}
void c1b_stage_dump(void)
{
    printk("C1B_STAGE_META cap=%u count=%u lost=%u hz=%u timer_announcements=%u\n", CAP, count, lost,
           (unsigned int)sys_clock_hw_cycles_per_sec(), (unsigned int)atomic_get(&timer_announcements));
    for (unsigned int i = 0; i < count; ++i)
        printk("C1B_STAGE i=%u cycle=%u kind=%d id=%u value=%d\n", i, events[i].cycle,
               events[i].kind, events[i].id, events[i].value);
}
