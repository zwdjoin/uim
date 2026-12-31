/* Test only, one slot per RX descriptor. */
#include <zephyr/kernel.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/sys/printk.h>

extern struct k_mem_slab rx_pkts;
static struct k_spinlock lock;
static struct slot { uint32_t start; bool live, queued; } slots[CONFIG_NET_PKT_RX_COUNT];
static struct stats {
    unsigned int live, peak, alloc, fail, freed, anomaly, longest, queued, high, fail_q, entered;
} stats;

static struct slot *lookup(void *p)
{
    uintptr_t off = (uintptr_t)p - (uintptr_t)rx_pkts.buffer;
    return off < sizeof(struct net_pkt) * ARRAY_SIZE(slots) && !(off % sizeof(struct net_pkt))
        ? &slots[off / sizeof(struct net_pkt)] : NULL;
}

extern int __real_k_mem_slab_alloc(struct k_mem_slab *, void **, k_timeout_t);
int __wrap_k_mem_slab_alloc(struct k_mem_slab *s, void **out, k_timeout_t timeout)
{
    int rc = __real_k_mem_slab_alloc(s, out, timeout);
    if (s != &rx_pkts) return rc;
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (rc) {
        stats.fail++;
        stats.fail_q = stats.queued;
    } else {
        struct slot *slot = lookup(*out);
        if (!slot || slot->live) stats.anomaly++;
        else {
            *slot = (struct slot){ .live = true, .start = k_uptime_get_32() };
            stats.alloc++;
            stats.live++;
            stats.peak = MAX(stats.peak, stats.live);
        }
    }
    k_spin_unlock(&lock, key);
    return rc;
}

extern void __real_k_mem_slab_free(struct k_mem_slab *, void *);
void __wrap_k_mem_slab_free(struct k_mem_slab *s, void *p)
{
    if (s == &rx_pkts) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        struct slot *slot = lookup(p);
        if (!slot || !slot->live) stats.anomaly++;
        else {
            uint32_t elapsed = k_uptime_get_32() - slot->start;
            stats.longest = MAX(stats.longest, elapsed);
            if (slot->queued) { stats.anomaly++; stats.queued--; }
            slot->live = false;
            stats.live--;
            stats.freed++;
        }
        k_spin_unlock(&lock, key);
    }
    __real_k_mem_slab_free(s, p);
}

extern void __real_net_tc_submit_to_rx_queue(uint8_t, struct net_pkt *);
void __wrap_net_tc_submit_to_rx_queue(uint8_t tc, struct net_pkt *pkt)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct slot *slot = lookup(pkt);
    if (slot && slot->live && !slot->queued) {
        slot->queued = true;
        stats.entered++;
        stats.queued++;
        stats.high = MAX(stats.high, stats.queued);
    }
    k_spin_unlock(&lock, key);
    __real_net_tc_submit_to_rx_queue(tc, pkt);
}

extern void __real_net_process_rx_packet(struct net_pkt *);
void __wrap_net_process_rx_packet(struct net_pkt *pkt)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct slot *slot = lookup(pkt);
    if (slot && slot->live && slot->queued) {
        slot->queued = false;
        stats.queued--;
    }
    k_spin_unlock(&lock, key);
    __real_net_process_rx_packet(pkt);
}

void rx_lifetime_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct stats s = stats;
    k_spin_unlock(&lock, key);
    printk("C1B_LIFE total=%u live=%u peak=%u alloc=%u fail=%u freed=%u anomaly=%u longest_ms=%u queued=%u high=%u fail_q=%u entered=%u\n",
           CONFIG_NET_PKT_RX_COUNT, s.live, s.peak, s.alloc, s.fail, s.freed, s.anomaly,
           s.longest, s.queued, s.high, s.fail_q, s.entered);
}
