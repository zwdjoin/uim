/* Test-only RX pipeline observations. SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/net_if.h>
#include <stdint.h>

extern void uim_c1b_mac_event(uint32_t, int32_t, int32_t, int32_t, int32_t);

static void observe(uint32_t kind, struct net_pkt *pkt, int result)
{
    struct net_pkt_cursor cursor;
    uint8_t bytes[32];
    uint32_t hash = 2166136261U;
    size_t len = net_pkt_get_len(pkt);
    size_t n = MIN(len, sizeof(bytes));

    net_pkt_cursor_backup(pkt, &cursor);
    net_pkt_cursor_init(pkt);
    if (net_pkt_read(pkt, bytes, n) == 0) {
        for (size_t i = 0; i < n; ++i) hash = (hash ^ bytes[i]) * 16777619U;
    } else {
        hash = 0;
    }
    net_pkt_cursor_restore(pkt, &cursor);
    uim_c1b_mac_event(kind, (uintptr_t)pkt, len, hash, result);
}

extern int __real_net_recv_data(struct net_if *, struct net_pkt *);
int __wrap_net_recv_data(struct net_if *iface, struct net_pkt *pkt)
{
    observe(30, pkt, 0);
    return __real_net_recv_data(iface, pkt);
}
extern enum net_verdict __real_net_if_recv_data(struct net_if *, struct net_pkt *);
enum net_verdict __wrap_net_if_recv_data(struct net_if *iface, struct net_pkt *pkt)
{
    observe(31, pkt, 0);
    enum net_verdict rc = __real_net_if_recv_data(iface, pkt);
    uim_c1b_mac_event(32, (uintptr_t)pkt, rc, 0, 0);
    return rc;
}
extern enum net_verdict __real_net_ipv6_input(struct net_pkt *, bool);
enum net_verdict __wrap_net_ipv6_input(struct net_pkt *pkt, bool loopback)
{
    observe(33, pkt, loopback);
    enum net_verdict rc = __real_net_ipv6_input(pkt, loopback);
    uim_c1b_mac_event(34, (uintptr_t)pkt, rc, 0, 0);
    return rc;
}
union net_ip_header;
union net_proto_header;
extern enum net_verdict __real_net_conn_input(struct net_pkt *, union net_ip_header *,
                                              uint8_t, union net_proto_header *);
enum net_verdict __wrap_net_conn_input(struct net_pkt *pkt, union net_ip_header *ip,
                                        uint8_t proto, union net_proto_header *hdr)
{
    observe(35, pkt, proto);
    enum net_verdict rc = __real_net_conn_input(pkt, ip, proto, hdr);
    uim_c1b_mac_event(36, (uintptr_t)pkt, rc, proto, 0);
    return rc;
}
extern struct net_if_addr *__real_net_if_ipv6_addr_lookup(const struct in6_addr *, struct net_if **);
struct net_if_addr *__wrap_net_if_ipv6_addr_lookup(const struct in6_addr *addr, struct net_if **iface)
{
    struct net_if_addr *found = __real_net_if_ipv6_addr_lookup(addr, iface);
    uim_c1b_mac_event(40, addr->s6_addr[15], addr->s6_addr[14], found != NULL, 0);
    return found;
}
extern struct net_if_addr *__real_net_if_ipv6_addr_add(struct net_if *, struct in6_addr *,
                                                       enum net_addr_type, uint32_t);
struct net_if_addr *__wrap_net_if_ipv6_addr_add(struct net_if *iface, struct in6_addr *addr,
                                                enum net_addr_type type, uint32_t lifetime)
{
    struct net_if_addr *result = __real_net_if_ipv6_addr_add(iface, addr, type, lifetime);
    uim_c1b_mac_event(41, addr->s6_addr[15], addr->s6_addr[14], result != NULL, 0);
    return result;
}
