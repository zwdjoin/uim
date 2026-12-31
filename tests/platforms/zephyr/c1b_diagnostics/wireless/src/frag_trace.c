/* Test-only observer. The reassembler may consume pkt, so copy metadata first. */
#include <zephyr/kernel.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_core.h>
#include <zephyr/sys/printk.h>
#include <string.h>

#ifdef C1B_TRACE_WINDOW
#include <zephyr/sys/atomic.h>
extern atomic_t c1b_trace_active;
#endif
#define CAP 64
struct frag_event {
    uint32_t cycle, length, completed_length;
    uint16_t size, tag, offset;
    int verdict;
    uint8_t dispatch, src_len, dst_len, src[8], dst[8];
};
static struct frag_event events[CAP];
static struct k_spinlock lock;
static unsigned int count, lost, peak;
static bool frozen;
extern enum net_verdict __real_ieee802154_6lo_reassemble(struct net_pkt *pkt);
static uint8_t copy_addr(uint8_t *dst, struct net_linkaddr *addr)
{
    if (!addr || !addr->addr || addr->len > 8) return 0;
    memcpy(dst, addr->addr, addr->len);
    return addr->len;
}
enum net_verdict __wrap_ieee802154_6lo_reassemble(struct net_pkt *pkt)
{
#ifdef C1B_TRACE_WINDOW
    if (!atomic_get(&c1b_trace_active)) return __real_ieee802154_6lo_reassemble(pkt);
#endif
    struct frag_event e = {0};
    bool fragment = false;
    if (pkt && pkt->buffer && pkt->buffer->len >= 4) {
        const uint8_t *p = pkt->buffer->data;
        unsigned int type = p[0] & 0xf8;
        if (type == 0xc0 || (type == 0xe0 && pkt->buffer->len >= 5)) {
            fragment = true;
            e.cycle = k_cycle_get_32();
            e.length = net_pkt_get_len(pkt);
            e.dispatch = type;
            e.size = ((p[0] & 7) << 8) | p[1];
            e.tag = (p[2] << 8) | p[3];
            e.offset = type == 0xe0 ? p[4] * 8 : 0;
            e.src_len = copy_addr(e.src, net_pkt_lladdr_src(pkt));
            e.dst_len = copy_addr(e.dst, net_pkt_lladdr_dst(pkt));
        }
    }
    enum net_verdict rc = __real_ieee802154_6lo_reassemble(pkt);
    if (fragment) {
        e.verdict = rc;
        if (rc == NET_CONTINUE && pkt) e.completed_length = net_pkt_get_len(pkt);
        k_spinlock_key_t key = k_spin_lock(&lock);
        if (!frozen) {
            if (count == CAP) ++lost;
            else { events[count++] = e; if (count > peak) peak = count; }
        }
        k_spin_unlock(&lock, key);
    }
    return rc;
}
void c1b_frag_freeze(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    frozen = true;
    k_spin_unlock(&lock, key);
}
void c1b_frag_dump(void)
{
    c1b_frag_freeze();
    printk("C1B_FRAG_BEGIN capacity=%u peak=%u count=%u dropped=%u\n", CAP, peak, count, lost);
    for (unsigned int i = 0; i < count; ++i) {
        struct frag_event *e = &events[i];
        printk("C1B_FRAG i=%u cycle=%u dispatch=%u size=%u tag=%u offset=%u len=%u verdict=%d outlen=%u src=",
               i, e->cycle, e->dispatch, e->size, e->tag, e->offset, e->length,
               e->verdict, e->completed_length);
        for (unsigned int j = 0; j < e->src_len; ++j) printk("%02x", e->src[j]);
        printk(" dst=");
        for (unsigned int j = 0; j < e->dst_len; ++j) printk("%02x", e->dst[j]);
        printk("\n");
    }
    printk("C1B_FRAG_END count=%u dropped=%u\n", count, lost);
}
