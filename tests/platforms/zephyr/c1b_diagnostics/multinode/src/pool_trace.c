/* Test-only failed RX allocation trace. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/buf.h>
#include <zephyr/sys/printk.h>

#define CAP 128
struct failure { uintptr_t caller; size_t size; unsigned int slabs, buffers; };
static struct failure failures[CAP];
static unsigned int count;
static struct k_spinlock lock;
extern struct net_pkt *__real_net_pkt_rx_alloc_with_buffer(struct net_if *, size_t,
                    sa_family_t, enum net_ip_protocol, k_timeout_t);

struct net_pkt *__wrap_net_pkt_rx_alloc_with_buffer(struct net_if *iface, size_t size,
                    sa_family_t family, enum net_ip_protocol proto, k_timeout_t timeout)
{
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    struct net_pkt *pkt = __real_net_pkt_rx_alloc_with_buffer(iface, size, family, proto, timeout);
    if (!pkt) {
        struct k_mem_slab *slab;
        struct net_buf_pool *pool;
        net_pkt_get_info(&slab, NULL, &pool, NULL);
        struct failure r = { caller, size, k_mem_slab_num_free_get(slab),
                             (unsigned int)atomic_get(&pool->avail_count) };
        k_spinlock_key_t key = k_spin_lock(&lock);
        if (count < CAP) failures[count] = r;
        ++count;
        k_spin_unlock(&lock, key);
    }
    return pkt;
}

void c1b_pool_trace_dump(void)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    unsigned int n = count;
    k_spin_unlock(&lock, key);
    printk("C1B_POOL_META cap=%u count=%u lost=%u\n", CAP, MIN(n, CAP), n > CAP ? n-CAP : 0);
    for (unsigned int i = 0; i < MIN(n, CAP); ++i) {
        struct failure *r = &failures[i];
        printk("C1B_POOL_FAIL i=%u caller=%u size=%u slab_free=%u buf_free=%u\n",
               i, (unsigned int)r->caller, (unsigned int)r->size, r->slabs, r->buffers);
    }
}
