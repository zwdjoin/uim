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

ZTEST_SUITE(reass_cache, NULL, NULL, NULL, NULL, NULL);
