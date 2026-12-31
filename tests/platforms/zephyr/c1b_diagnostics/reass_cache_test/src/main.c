/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/ztest.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_core.h>
#include "ieee802154_6lo_fragment.h"

static struct net_pkt *first_fragment(uint16_t tag)
{
    uint8_t bytes[80] = {0xc0, 200, tag >> 8, tag & 0xff, 0x41, 0x60};
    struct net_pkt *pkt = net_pkt_rx_alloc(K_SECONDS(1));
    zassert_not_null(pkt);
    struct net_buf *buf = net_pkt_get_frag(pkt, sizeof(bytes), K_SECONDS(1));
    zassert_not_null(buf);
    net_buf_add_mem(buf, bytes, sizeof(bytes));
    net_pkt_frag_add(pkt, buf);
    return pkt;
}

ZTEST(reass_cache, test_two_incomplete_datagrams)
{
    struct net_pkt *first = first_fragment(1);
    struct net_pkt *second = first_fragment(2);
    zassert_equal(ieee802154_6lo_reassemble(first), NET_OK);
    enum net_verdict result = ieee802154_6lo_reassemble(second);
#if CONFIG_NET_L2_IEEE802154_FRAGMENT_REASS_CACHE_SIZE == 1
    zassert_equal(result, NET_DROP);
    net_pkt_unref(second);
#else
    zassert_equal(result, NET_OK);
#endif
    /* Accepted packets belong to the reassembly cache until timeout. */
}


/* Two peers send an uncompressed IPv6 header and eight payload bytes. */
static struct net_pkt *peer_fragment(uint8_t peer, bool first)
{
    static uint8_t addresses[][2] = {{1, 1}, {2, 2}};
    uint8_t head[45] = {0xc0, 48, 0, 42, 0x41, 0x60, 0, 0, 0, 0, 8, 59, 64};
    uint8_t tail[13] = {0xe0, 48, 0, 42, 5};
    struct net_pkt *pkt = net_pkt_rx_alloc(K_SECONDS(1));
    zassert_not_null(pkt);
    struct net_buf *buf = net_pkt_get_frag(pkt, sizeof(head), K_SECONDS(1));
    zassert_not_null(buf);
    head[28] = peer;
    tail[5] = peer;
    net_buf_add_mem(buf, first ? head : tail, first ? sizeof(head) : sizeof(tail));
    net_pkt_frag_add(pkt, buf);
    net_pkt_lladdr_src(pkt)->addr = addresses[peer];
    net_pkt_lladdr_src(pkt)->len = 2;
    net_pkt_set_overwrite(pkt, true);
    return pkt;
}

static void expire_entries(void *fixture)
{
    k_sleep(K_MSEC(CONFIG_NET_L2_IEEE802154_REASSEMBLY_TIMEOUT * 1000 + 100));
}

ZTEST(reass_cache, test_peer_isolation)
{
    struct k_mem_slab *rx;
    net_pkt_get_info(&rx, NULL, NULL, NULL);
    zassert_equal(ieee802154_6lo_reassemble(peer_fragment(0, true)), NET_OK);
    struct net_pkt *other = peer_fragment(1, false);
    enum net_verdict v = ieee802154_6lo_reassemble(other);
    printk("peer-B tail after peer-A head verdict=%d free=%u\n", v, k_mem_slab_num_free_get(rx));
    if (v != NET_OK) {
        net_pkt_unref(other);
    }
#if CONFIG_NET_L2_IEEE802154_FRAGMENT_REASS_CACHE_SIZE == 1
    zassert_equal(v, NET_DROP);
#else
    zassert_equal(v, NET_OK);
#endif
    for (int i = 0; i < MIN(CONFIG_NET_L2_IEEE802154_FRAGMENT_REASS_CACHE_SIZE, 2); i++) {
        struct net_pkt *pkt = peer_fragment(i, i == 1);
        zassert_equal(ieee802154_6lo_reassemble(pkt), NET_CONTINUE);
        uint8_t data[48];
        zassert_ok(net_pkt_read(pkt, data, sizeof(data)));
        printk("peer=%d header=%u payload=%u length=%u\n", i, data[23], data[40], (unsigned)net_pkt_get_len(pkt));
        zassert_equal(data[23], i);
        zassert_equal(data[40], i);
        net_pkt_unref(pkt);
    }
    zassert_equal(k_mem_slab_num_free_get(rx), CONFIG_NET_PKT_RX_COUNT);
}
ZTEST_SUITE(reass_cache, NULL, NULL, NULL, expire_entries, NULL);

/* Force cancellation while a delayed callback is already running. */
static K_SEM_DEFINE(timeout_entered, 0, 1);
static K_SEM_DEFINE(timeout_release, 0, 1);
static K_SEM_DEFINE(timeout_finished, 0, 1);
static struct k_work_delayable gated_timeout;

static void gated_timeout_handler(struct k_work *work)
{
    ARG_UNUSED(work);
    k_sem_give(&timeout_entered);
    k_sem_take(&timeout_release, K_FOREVER);
    k_sem_give(&timeout_finished);
}

ZTEST(reass_cache, test_cancel_running_timeout)
{
    struct k_work_sync sync;
    k_work_init_delayable(&gated_timeout, gated_timeout_handler);
    zassert_true(k_work_reschedule(&gated_timeout, K_NO_WAIT) >= 0);
    zassert_ok(k_sem_take(&timeout_entered, K_SECONDS(2)));
    int state = k_work_cancel_delayable(&gated_timeout);
    printk("C1B_CANCEL_RUNNING state=%d\n", state);
    zassert_true(state & K_WORK_RUNNING);
    zassert_not_equal(k_sem_take(&timeout_finished, K_NO_WAIT), 0);
    k_sem_give(&timeout_release);
    zassert_ok(k_sem_take(&timeout_finished, K_SECONDS(2)));
    k_work_cancel_delayable_sync(&gated_timeout, &sync);
}

/* Hold the actual reassembly timeout before it takes the cache lock. */
static atomic_t gate_reass_timeout;
static K_SEM_DEFINE(reass_entered, 0, 1);
static K_SEM_DEFINE(reass_release, 0, 1);
static K_SEM_DEFINE(reass_drained, 0, 1);

void c1b_reass_timeout_entered(void)
{
    if (atomic_cas(&gate_reass_timeout, 1, 0)) {
        k_sem_give(&reass_entered);
        k_sem_take(&reass_release, K_FOREVER);
    }
}

static void reass_queue_barrier(struct k_work *work)
{
    ARG_UNUSED(work);
    k_sem_give(&reass_drained);
}

ZTEST(reass_cache, test_timeout_overlaps_slot_reuse)
{
    static struct k_work barrier;
    atomic_set(&gate_reass_timeout, 1);
    zassert_equal(ieee802154_6lo_reassemble(peer_fragment(0, true)), NET_OK);
    zassert_ok(k_sem_take(&reass_entered,
        K_SECONDS(CONFIG_NET_L2_IEEE802154_REASSEMBLY_TIMEOUT + 3)));

    /* Complete and reuse the same slot while its old timeout is running. */
    struct net_pkt *pkt = peer_fragment(0, false);
    zassert_equal(ieee802154_6lo_reassemble(pkt), NET_CONTINUE);
    net_pkt_unref(pkt);
    zassert_equal(ieee802154_6lo_reassemble(peer_fragment(0, true)), NET_OK);
    k_sem_give(&reass_release);
    k_work_init(&barrier, reass_queue_barrier);
    zassert_true(k_work_submit(&barrier) >= 0);
    zassert_ok(k_sem_take(&reass_drained, K_SECONDS(2)));

    pkt = peer_fragment(0, false);
    zassert_equal(ieee802154_6lo_reassemble(pkt), NET_CONTINUE);
    net_pkt_unref(pkt);
}
