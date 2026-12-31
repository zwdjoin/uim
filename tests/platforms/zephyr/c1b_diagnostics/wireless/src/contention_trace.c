/* Test-only bounded observations of per-interface contention feedback. */
#include <zephyr/kernel.h>
#include <zephyr/net/ieee802154.h>
#include <zephyr/net/net_if.h>
#include <zephyr/sys/printk.h>
#define CAP 2048
struct sample { uint32_t start, end; int32_t before, after, result; };
static struct sample samples[CAP];
static unsigned int count, lost;
extern int __real_ieee802154_csma_ca_tx(struct net_if *, struct net_pkt *,
                                       struct net_buf *, bool *);
int __wrap_ieee802154_csma_ca_tx(struct net_if *iface, struct net_pkt *pkt,
                                struct net_buf *frag, bool *ack)
{
    struct ieee802154_context *ctx = net_if_l2_data(iface);
    struct sample s = {.start=k_uptime_get_32(), .before=atomic_get(&ctx->contention_level)};
    s.result = __real_ieee802154_csma_ca_tx(iface, pkt, frag, ack);
    s.end = k_uptime_get_32();
    s.after = atomic_get(&ctx->contention_level);
    if (count < CAP) samples[count++] = s; else lost++;
    return s.result;
}
void c1b_contention_dump(void)
{
    printk("C1B_CONTENTION_META cap=%u count=%u lost=%u\n", CAP, count, lost);
    for (unsigned int i=0; i<count; ++i) {
        struct sample s=samples[i];
        printk("C1B_CONTENTION i=%u start=%u end=%u before=%d after=%d rc=%d\n",
               i,s.start,s.end,s.before,s.after,s.result);
    }
}
