/* Test-only, bounded callback observation. */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <nrf_802154_types.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_core.h>
#define CAP 128
struct event { uint32_t cycle; int error; uint8_t dsn, length; };
static struct event events[CAP];
static struct k_spinlock lock;
static unsigned int count, dropped;
static bool frozen;
static void record(uint8_t *frame, int error)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (!frozen) {
        if (count == CAP) ++dropped;
        else {
            struct event *e = &events[count++];
            e->cycle = k_cycle_get_32(); e->error = error;
            e->length = frame ? frame[0] : 0;
            e->dsn = frame && frame[0] >= 5 ? frame[3] : 0;
        }
    }
    k_spin_unlock(&lock, key);
}
extern void __real_nrf_802154_notify_transmitted(uint8_t *, nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmitted(uint8_t *f, const nrf_802154_transmit_done_metadata_t *m)
{
    record(f, 0); __real_nrf_802154_notify_transmitted(f, m);
}
extern void __real_nrf_802154_notify_transmit_failed(uint8_t *, int, const nrf_802154_transmit_done_metadata_t *);
void __wrap_nrf_802154_notify_transmit_failed(uint8_t *f, int error, const nrf_802154_transmit_done_metadata_t *m)
{
    record(f, error); __real_nrf_802154_notify_transmit_failed(f, error, m);
}
struct ieee802154_6lo_fragment_ctx;
struct stage_event { uint32_t size; int stage, result, family; };
static struct stage_event stages[CAP];
static unsigned int stage_count, stage_lost;
static void stage_record(int stage, int result, size_t size, int family)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (!frozen) {
        if (stage_count == CAP) ++stage_lost;
        else stages[stage_count++] = (struct stage_event){size, stage, result, family};
    }
    k_spin_unlock(&lock, key);
}
extern enum net_verdict __real_net_ipv6_prepare_for_send(struct net_pkt *);
enum net_verdict __wrap_net_ipv6_prepare_for_send(struct net_pkt *p)
{
    size_t size = net_pkt_get_len(p); int family = net_pkt_family(p);
    enum net_verdict r = __real_net_ipv6_prepare_for_send(p);
    stage_record(1, r, size, family); return r;
}
extern int __real_ieee802154_6lo_encode_pkt(struct net_if *, struct net_pkt *,
    struct ieee802154_6lo_fragment_ctx *, uint8_t, uint8_t);
int __wrap_ieee802154_6lo_encode_pkt(struct net_if *i, struct net_pkt *p,
    struct ieee802154_6lo_fragment_ctx *f, uint8_t h, uint8_t a)
{
    size_t size = net_pkt_get_len(p); int family = net_pkt_family(p);
    int r = __real_ieee802154_6lo_encode_pkt(i, p, f, h, a);
    stage_record(2, r, size, family); return r;
}
extern struct net_buf *__real_ieee802154_6lo_fragment(
    struct ieee802154_6lo_fragment_ctx *, struct net_buf *, bool);
struct net_buf *__wrap_ieee802154_6lo_fragment(
    struct ieee802154_6lo_fragment_ctx *ctx, struct net_buf *b, bool iphc)
{
    struct net_buf *r = __real_ieee802154_6lo_fragment(ctx, b, iphc);
    stage_record(3, r != NULL, b->len, 0); return r;
}
extern bool __real_nrf_802154_transmit_csma_ca_raw(uint8_t *,
    const nrf_802154_transmit_csma_ca_metadata_t *);
bool __wrap_nrf_802154_transmit_csma_ca_raw(uint8_t *p,
    const nrf_802154_transmit_csma_ca_metadata_t *m)
{
    bool r = __real_nrf_802154_transmit_csma_ca_raw(p, m);
    stage_record(4, r, p ? p[0] : 0, p && p[0] >= 5 ? p[3] : 0);
    return r;
}
extern int __real_ieee802154_wait_for_clear_channel(struct net_if *);
int __wrap_ieee802154_wait_for_clear_channel(struct net_if *iface)
{
    int r = __real_ieee802154_wait_for_clear_channel(iface);
    stage_record(5, r, 0, 0); return r;
}
void c1b_tx_observe_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock); frozen = true; k_spin_unlock(&lock, key);
    printk("C1B_STAGE_BEGIN count=%u dropped=%u\n", stage_count, stage_lost);
    for (unsigned int i = 0; i < stage_count; ++i)
        printk("C1B_STAGE i=%u stage=%d result=%d size=%u family=%d\n",
               i, stages[i].stage, stages[i].result, stages[i].size, stages[i].family);
    printk("C1B_TX_OBS capacity=%u count=%u dropped=%u\n", CAP, count, dropped);
    for (unsigned int i = 0; i < count; ++i)
        printk("C1B_TX i=%u cycle=%u error=%d dsn=%u len=%u\n", i, events[i].cycle,
               events[i].error, events[i].dsn, events[i].length);
}
