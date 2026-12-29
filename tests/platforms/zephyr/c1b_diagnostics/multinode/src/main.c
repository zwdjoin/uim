/* Test-only IPv6 UDP contention workload. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/ieee802154_mgmt.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>
#include <string.h>
#include "ipv6.h"

#define COUNT 20
#define MAX_BYTES 1080
/* Set by the test runner before boot. */
__noinit volatile uint32_t c1b_multi_role, c1b_multi_nodes;
__noinit volatile uint32_t c1b_multi_bytes, c1b_multi_period_ms, c1b_multi_gate;
__noinit volatile uint32_t c1b_multi_expected_bytes, c1b_multi_recovery_ms;
struct event { uint32_t scheduled, start, end; int32_t rc; };
static struct event sends[COUNT];
static uint32_t received_at[COUNT], bitmap;
static uint8_t tx[MAX_BYTES], rx[MAX_BYTES];

static uint32_t ticks(void) { return k_cycle_get_32(); }
static int address(unsigned int id, struct sockaddr_in6 *s)
{
    char name[] = "fd00:2::1";
    name[8] = '0' + id;
    memset(s, 0, sizeof(*s));
    s->sin6_family = AF_INET6;
    s->sin6_port = htons(42422);
    return net_addr_pton(AF_INET6, name, &s->sin6_addr);
}
int main(void)
{
    unsigned int id = c1b_multi_role, nodes = c1b_multi_nodes;
    unsigned int bytes = c1b_multi_bytes, period = c1b_multi_period_ms;
    unsigned int expected_bytes = c1b_multi_expected_bytes, recovery_ms = c1b_multi_recovery_ms;
    if (!expected_bytes) expected_bytes = bytes;
    if (id < 1 || id > nodes || nodes < 2 || nodes > 4 || bytes > MAX_BYTES || !period)
        return 1;
    unsigned int next = id % nodes + 1;
    struct sockaddr_in6 local, peer;
    if (address(id, &local) || address(next, &peer)) return 2;
    struct net_if *iface = net_if_get_default();
    uint16_t pan = 0xcafe, channel = 26, short_addr = id;
    (void)net_if_down(iface);
    if (net_mgmt(NET_REQUEST_IEEE802154_SET_PAN_ID, iface, &pan, sizeof(pan)) ||
        net_mgmt(NET_REQUEST_IEEE802154_SET_CHANNEL, iface, &channel, sizeof(channel)) ||
        net_mgmt(NET_REQUEST_IEEE802154_SET_SHORT_ADDR, iface, &short_addr, sizeof(short_addr)) ||
        net_mgmt(NET_REQUEST_IEEE802154_SET_ACK, iface, NULL, 0)) return 3;
    if (net_if_up(iface) || !net_if_ipv6_addr_add(iface, &local.sin6_addr, NET_ADDR_MANUAL, 0))
        return 4;
    struct in6_addr prefix = local.sin6_addr;
    memset(&prefix.s6_addr[8], 0, 8);
    if (!net_if_ipv6_prefix_add(iface, &prefix, 64, 0)) return 5;
    static uint8_t mac[2];
    mac[1] = next;
    struct net_linkaddr ll = {.addr = mac, .len = 2, .type = NET_LINK_IEEE802154};
    if (!net_ipv6_nbr_add(iface, &peer.sin6_addr, &ll, false, NET_IPV6_NBR_STATE_STATIC))
        return 6;
    int fd = zsock_socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0 || zsock_bind(fd, (struct sockaddr *)&local, sizeof(local))) return 7;
    printk("C1B_MULTI_READY role=%u nodes=%u bytes=%u period=%u\n", id, nodes, bytes, period);
    while (!c1b_multi_gate) k_sleep(K_MSEC(1));
    uint32_t begin = ticks();
    int64_t start_ms = k_uptime_get(), deadline = start_ms + COUNT * period + 10000;
    unsigned int sent = 0;
    while (k_uptime_get() < deadline) {
        int64_t now = k_uptime_get();
        bool send_allowed = true;
#ifdef C1B_MULTI_ONE_WAY
        send_allowed = id == 1;
#endif
        if (send_allowed && sent < COUNT &&
            now >= start_ms + sent * period + (sent >= 15 ? recovery_ms : 0)) {
            struct event *e = &sends[sent];
            e->scheduled = (uint32_t)(sent * period);
            tx[0] = id; tx[1] = sent;
            for (unsigned int j = 2; j < bytes; ++j) tx[j] = (uint8_t)(j + id);
            e->start = ticks();
            e->rc = zsock_sendto(fd, tx, bytes, 0, (struct sockaddr *)&peer, sizeof(peer));
            e->end = ticks();
            ++sent;
        }
        while (true) {
            struct sockaddr_in6 from;
            socklen_t len = sizeof(from);
            int n = zsock_recvfrom(fd, rx, sizeof(rx), ZSOCK_MSG_DONTWAIT,
                                   (struct sockaddr *)&from, &len);
            if (n < 0) break;
            if (n == expected_bytes && n >= 2 && rx[0] >= 1 && rx[0] <= nodes && rx[1] < COUNT &&
                !(bitmap & BIT(rx[1]))) {
                struct sockaddr_in6 expected;
                unsigned int prev = (id + nodes - 2) % nodes + 1;
                if (rx[0] == prev && !address(prev, &expected) &&
                    !memcmp(&from.sin6_addr, &expected.sin6_addr, 16)) {
                    bool valid = true;
                    for (int j = 2; j < n; ++j) {
                        if (rx[j] != (uint8_t)(j + prev)) { valid = false; break; }
                    }
                    if (!valid) continue;
                    bitmap |= BIT(rx[1]);
                    received_at[rx[1]] = ticks();
                }
            }
        }
#ifdef C1B_MULTI_ONE_WAY
        if ((id == 1 && sent == COUNT && now >= start_ms + COUNT * period + 2000) ||
            (id == 2 && bitmap == (BIT(COUNT) - 1))) break;
#else
        if (sent == COUNT && bitmap == (BIT(COUNT) - 1)) break;
#endif
        k_sleep(K_MSEC(1));
    }
    uint32_t end = ticks();
    printk("C1B_MULTI_META role=%u nodes=%u bytes=%u period=%u hz=%u begin=%u end=%u bitmap=%u\n",
           id, nodes, bytes, period, sys_clock_hw_cycles_per_sec(), begin, end, bitmap);
    for (unsigned int i = 0; i < sent; ++i)
        printk("C1B_MULTI_SEND seq=%u scheduled_ms=%u start=%u end=%u rc=%d\n",
               i, sends[i].scheduled, sends[i].start, sends[i].end, sends[i].rc);
    for (unsigned int i = 0; i < COUNT; ++i)
        if (bitmap & BIT(i)) printk("C1B_MULTI_RECV seq=%u cycle=%u\n", i, received_at[i]);
#ifdef C1B_MAC_COUNTS
    extern void c1b_mac_counts_dump(void);
    c1b_mac_counts_dump();
#endif
#ifdef C1B_REQUEST_TRACE
    extern void nrf5_request_trace_dump(void);
    nrf5_request_trace_dump();
#endif
    printk("C1B_MULTI_DONE role=%u\n", id);
    zsock_close(fd);
    return 0;
}
