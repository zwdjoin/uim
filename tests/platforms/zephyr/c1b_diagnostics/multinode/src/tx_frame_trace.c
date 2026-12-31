/* Test-only CSMA result trace. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_if.h>
#include <zephyr/sys/printk.h>

#define CAP 1024
struct record {
    uint32_t start, end;
    uint16_t size, tag, src, dst, len;
    uint8_t dsn, dispatch, offset;
    int32_t result;
};
static struct record records[CAP];
static unsigned int count;
static struct k_spinlock lock;
extern int __real_ieee802154_csma_ca_tx(struct net_if *, struct net_pkt *,
                                        struct net_buf *, bool *);

int __wrap_ieee802154_csma_ca_tx(struct net_if *iface, struct net_pkt *pkt,
                                 struct net_buf *frag, bool *ack)
{
    struct record r = {0};
    if (frag && frag->len >= 13) {
        const uint8_t *p = frag->data;
        uint16_t fcf = p[0] | ((uint16_t)p[1] << 8);
        if ((fcf & 7) == 1 && ((fcf >> 10) & 3) == 2 &&
            ((fcf >> 14) & 3) == 2 && (fcf & 0x40)) {
            r.dsn = p[2];
            r.dst = p[5] | ((uint16_t)p[6] << 8);
            r.src = p[7] | ((uint16_t)p[8] << 8);
            r.dispatch = p[9] & 0xf8;
            if (r.dispatch == 0xc0 || r.dispatch == 0xe0) {
                r.size = ((p[9] & 7) << 8) | p[10];
                r.tag = ((uint16_t)p[11] << 8) | p[12];
                if (r.dispatch == 0xe0 && frag->len >= 14) r.offset = p[13];
            }
            r.len = frag->len;
        }
    }
    r.start = k_cycle_get_32();
    int result = __real_ieee802154_csma_ca_tx(iface, pkt, frag, ack);
    r.end = k_cycle_get_32();
    r.result = result;
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned int i = count;
    if (i < CAP) records[i] = r;
    ++count;
    k_spin_unlock(&lock, key);
    return result;
}

void c1b_tx_frame_trace_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned int n = count;
    k_spin_unlock(&lock, key);
    printk("C1B_TX_FRAME_META cap=%u count=%u lost=%u\n", CAP, MIN(n, CAP), n > CAP ? n-CAP : 0);
    for (unsigned int i = 0; i < MIN(n, CAP); ++i) {
        struct record *r = &records[i];
        printk("C1B_TX_FRAME i=%u src=%u dst=%u dsn=%u len=%u dispatch=%u size=%u "
               "tag=%u offset=%u start=%u end=%u rc=%d\n", i, r->src, r->dst, r->dsn,
               r->len, r->dispatch, r->size, r->tag, r->offset, r->start, r->end, r->result);
    }
}
