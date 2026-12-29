/* Test-only observation of 6LoWPAN reassembly verdicts. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_core.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#define CAP 512
struct record {
    uint16_t size, tag;
    uint8_t dispatch, offset, header_len;
    int8_t verdict;
};
static struct record records[CAP];
static unsigned int count;
static struct k_spinlock lock;
extern enum net_verdict __real_ieee802154_6lo_reassemble(struct net_pkt *);

enum net_verdict __wrap_ieee802154_6lo_reassemble(struct net_pkt *pkt)
{
    struct record r = {0};
    if (pkt && pkt->buffer && pkt->buffer->len) {
        const uint8_t *p = pkt->buffer->data;
        r.header_len = MIN(pkt->buffer->len, 5);
        r.dispatch = p[0] & 0xf8;
        if (r.header_len >= 4) {
            r.size = ((p[0] & 7) << 8) | p[1];
            r.tag = (p[2] << 8) | p[3];
        }
        if (r.header_len >= 5 && r.dispatch == 0xe0) r.offset = p[4];
    }
    enum net_verdict v = __real_ieee802154_6lo_reassemble(pkt);
    r.verdict = v;
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned int i = count;
    if (i < CAP) records[i] = r;
    ++count;
    k_spin_unlock(&lock, key);
    return v;
}

void c1b_reass_trace_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned int n = count;
    k_spin_unlock(&lock, key);
    /* Published records are immutable after count is advanced. */
    printk("C1B_REASS_META cap=%u count=%u lost=%u ok=%d continue=%d drop=%d\n",
           CAP, MIN(n, CAP), n > CAP ? n - CAP : 0, NET_OK, NET_CONTINUE, NET_DROP);
    for (unsigned int i = 0; i < MIN(n, CAP); ++i) {
        struct record *r = &records[i];
        printk("C1B_REASS i=%u dispatch=%u size=%u tag=%u offset=%u hdr=%u verdict=%d\n",
               i, r->dispatch, r->size, r->tag, r->offset, r->header_len, r->verdict);
    }
}
