/* Test-only IPv6 UDP contention workload. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/ieee802154_mgmt.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/atomic.h>
#include <errno.h>
#include <string.h>
#include "ipv6.h"
#ifdef C1B_NET_STATS
#include <zephyr/net/net_stats.h>
#endif

#define COUNT 20
#define MAX_BYTES 1080
/* Set by the test runner before boot. */
__noinit volatile uint32_t c1b_multi_role, c1b_multi_nodes;
__noinit volatile uint32_t c1b_multi_bytes, c1b_multi_period_ms, c1b_multi_gate;
__noinit volatile uint32_t c1b_multi_expected_bytes, c1b_multi_recovery_ms;
#ifdef C1B_MULTI_GLOBAL_WINDOW
__noinit volatile uint32_t c1b_multi_window_ms;
#endif
struct event { uint32_t scheduled, start, end; int32_t rc; };
static struct event sends[COUNT];
static uint32_t received_at[COUNT];
static atomic_t bitmap;
static atomic_t rx_errors;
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
static void drain_rx(int fd, unsigned int expected_bytes, unsigned int id, unsigned int nodes)
{
    for (unsigned int batch = 0; batch < 64; ++batch) {
        struct sockaddr_in6 from;
        socklen_t len = sizeof(from);
        int n = zsock_recvfrom(fd, rx, sizeof(rx), ZSOCK_MSG_DONTWAIT,
                               (struct sockaddr *)&from, &len);
        if (n < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                atomic_inc(&rx_errors);
            }
            break;
        }
        if (n == expected_bytes && n >= 2 && rx[0] >= 1 && rx[0] <= nodes && rx[1] < COUNT &&
            !(atomic_get(&bitmap) & BIT(rx[1]))) {
            struct sockaddr_in6 expected;
            unsigned int prev = (id + nodes - 2) % nodes + 1;
            if (rx[0] == prev && !address(prev, &expected) &&
                !memcmp(&from.sin6_addr, &expected.sin6_addr, 16)) {
                bool valid = true;
                for (int j = 2; j < n; ++j) {
                    if (rx[j] != (uint8_t)(j + prev)) { valid = false; break; }
                }
                if (!valid) continue;
                received_at[rx[1]] = ticks();
                atomic_or(&bitmap, BIT(rx[1]));
            }
        }
    }
}

#ifdef C1B_MULTI_RX_THREAD
K_THREAD_STACK_DEFINE(c1b_multi_rx_stack, 2048);
static struct k_thread rx_thread;
static atomic_t rx_running;
static struct {
    int fd;
    unsigned int expected_bytes, id, nodes;
} rx_args;

static void rx_worker(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    while (atomic_get(&rx_running)) {
        drain_rx(rx_args.fd, rx_args.expected_bytes, rx_args.id, rx_args.nodes);
        k_sleep(K_MSEC(1));
    }
}
#endif

#ifdef C1B_TX_DRAIN
#include "tx_drain.h"
#endif

int main(void)
{
    unsigned int id = c1b_multi_role, nodes = c1b_multi_nodes;
    unsigned int bytes = c1b_multi_bytes, period = c1b_multi_period_ms;
    unsigned int expected_bytes = c1b_multi_expected_bytes, recovery_ms = c1b_multi_recovery_ms;
    if (!expected_bytes) expected_bytes = bytes;
#ifdef C1B_MULTI_GLOBAL_WINDOW
    if (c1b_multi_window_ms < COUNT * period) return 8;
#endif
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
    int tx_fd = fd;
#ifdef C1B_SPLIT
    struct sockaddr_in6 source = local;
    source.sin6_port = htons(42423);
    tx_fd = zsock_socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (tx_fd < 0 || zsock_bind(tx_fd, (struct sockaddr *)&source, sizeof(source))) return 8;
#endif
#ifdef C1B_MULTI_RX_THREAD
    printk("C1B_MULTI_RX_MODE thread\n");
#else
    printk("C1B_MULTI_RX_MODE inline\n");
#endif
    printk("C1B_MULTI_READY role=%u nodes=%u bytes=%u period=%u\n", id, nodes, bytes, period);
    while (!c1b_multi_gate) k_sleep(K_MSEC(1));
#ifdef C1B_MULTI_RX_THREAD
    rx_args.fd = fd;
    rx_args.expected_bytes = expected_bytes;
    rx_args.id = id;
    rx_args.nodes = nodes;
    atomic_set(&rx_running, 1);
    k_thread_create(&rx_thread, c1b_multi_rx_stack, K_THREAD_STACK_SIZEOF(c1b_multi_rx_stack),
                    rx_worker, NULL, NULL, NULL, K_PRIO_PREEMPT(7), 0, K_NO_WAIT);
#endif
    uint32_t begin = ticks();
    int64_t start_ms = k_uptime_get(), deadline = start_ms + COUNT * period + 10000;
#ifdef C1B_MULTI_GLOBAL_WINDOW
    deadline = start_ms + c1b_multi_window_ms;
    printk("C1B_MULTI_WINDOW ms=%u\n", c1b_multi_window_ms);
#endif
    unsigned int sent = 0;
    int64_t resume_at = 0;
    while (k_uptime_get() < deadline) {
        int64_t now = k_uptime_get();
        bool send_allowed = true;
#ifdef C1B_MULTI_ONE_WAY
        send_allowed = id == 1;
#endif
        if (send_allowed && sent < COUNT && now >= resume_at &&
            now >= start_ms + sent * period + (sent >= 15 ? recovery_ms : 0)) {
            struct event *e = &sends[sent];
            e->scheduled = (uint32_t)(sent * period);
            tx[0] = id; tx[1] = sent;
            for (unsigned int j = 2; j < bytes; ++j) tx[j] = (uint8_t)(j + id);
            e->start = ticks();
#ifdef C1B_TX_DRAIN
            atomic_ptr_set(&sender, k_current_get());
#endif
            e->rc = zsock_sendto(tx_fd, tx, bytes, 0, (struct sockaddr *)&peer, sizeof(peer));
            e->end = ticks();
#ifdef C1B_TX_DRAIN
            atomic_ptr_clear(&sender);
            if (atomic_ptr_get(&pending_tx)) {
                if (k_sem_take(&tx_done, K_SECONDS(3))) {
                    printk("C1B_TX_DRAIN_TIMEOUT seq=%u\n", sent);
                    break;
                }
                atomic_ptr_clear(&pending_tx);
            } else if (e->rc >= 0) {
                printk("C1B_TX_DRAIN_UNTRACKED seq=%u\n", sent);
                break;
            }
#endif
            ++sent;
            if (sent == 15 && recovery_ms) resume_at = k_uptime_get() + recovery_ms + 1;
        }
#ifndef C1B_MULTI_RX_THREAD
        drain_rx(fd, expected_bytes, id, nodes);
#endif
#if defined(C1B_MULTI_GLOBAL_WINDOW)
        /* Observe the entire window even after local completion. */
#elif defined(C1B_MULTI_ONE_WAY)
        if ((id == 1 && sent == COUNT && now >= start_ms + COUNT * period + 2000) ||
            (id == 2 && atomic_get(&bitmap) == (BIT(COUNT) - 1))) break;
#else
        if (sent == COUNT && atomic_get(&bitmap) == (BIT(COUNT) - 1)) break;
#endif
        k_sleep(K_MSEC(1));
    }
#ifdef C1B_MULTI_GLOBAL_WINDOW
    printk("C1B_MULTI_WINDOW_ELAPSED ms=%lld\n", (long long)(k_uptime_get() - start_ms));
#endif
#ifdef C1B_MULTI_RX_THREAD
    atomic_clear(&rx_running);
    k_thread_join(&rx_thread, K_FOREVER);
#endif
#ifdef C1B_NET_STATS
    struct net_stats_ip ip_stats = {0};
    struct net_stats_udp udp_stats = {0};
    int ip_rc = net_mgmt(NET_REQUEST_STATS_GET_IPV6, iface, &ip_stats, sizeof(ip_stats));
    int udp_rc = net_mgmt(NET_REQUEST_STATS_GET_UDP, iface, &udp_stats, sizeof(udp_stats));
    printk("C1B_NET_STATS ip_rc=%d udp_rc=%d ip_recv=%u ip_sent=%u ip_drop=%u "
           "udp_recv=%u udp_sent=%u udp_drop=%u udp_chkerr=%u\n",
           ip_rc, udp_rc, (unsigned int)ip_stats.recv, (unsigned int)ip_stats.sent,
           (unsigned int)ip_stats.drop, (unsigned int)udp_stats.recv,
           (unsigned int)udp_stats.sent, (unsigned int)udp_stats.drop,
           (unsigned int)udp_stats.chkerr);
#endif
    uint32_t end = ticks();
    uint32_t received_bitmap = (uint32_t)atomic_get(&bitmap);
    printk("C1B_MULTI_META role=%u nodes=%u bytes=%u period=%u hz=%u begin=%u end=%u bitmap=%u\n",
           id, nodes, bytes, period, sys_clock_hw_cycles_per_sec(), begin, end, received_bitmap);
    printk("C1B_MULTI_RX_ERRORS count=%ld\n", (long)atomic_get(&rx_errors));
    for (unsigned int i = 0; i < sent; ++i)
        printk("C1B_MULTI_SEND seq=%u scheduled_ms=%u start=%u end=%u rc=%d\n",
               i, sends[i].scheduled, sends[i].start, sends[i].end, sends[i].rc);
    for (unsigned int i = 0; i < COUNT; ++i)
        if (received_bitmap & BIT(i)) printk("C1B_MULTI_RECV seq=%u cycle=%u\n", i, received_at[i]);
#ifdef C1B_POOL_TRACE
    extern void c1b_pool_trace_dump(void);
    c1b_pool_trace_dump();
#endif
#ifdef C1B_CCA_ATTEMPTS
    extern void c1b_cca_attempt_dump(void);
    c1b_cca_attempt_dump();
#endif
#ifdef C1B_TX_FRAME_TRACE
    extern void c1b_tx_frame_trace_dump(void);
    c1b_tx_frame_trace_dump();
#endif
#ifdef C1B_REASS_TRACE
    extern void c1b_reass_trace_dump(void);
    c1b_reass_trace_dump();
#endif
#ifdef C1B_MAC_COUNTS
    extern void c1b_mac_counts_dump(void);
    c1b_mac_counts_dump();
#endif
#ifdef C1B_REQUEST_TRACE
    extern void nrf5_request_trace_dump(void);
    nrf5_request_trace_dump();
#endif
#ifdef C1B_RX_LIFETIME
    extern void rx_lifetime_dump(void);
    rx_lifetime_dump();
#endif
    printk("C1B_MULTI_DONE role=%u\n", id);
    if (tx_fd != fd) zsock_close(tx_fd);
    zsock_close(fd);
    return 0;
}
