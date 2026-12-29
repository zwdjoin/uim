/* Test-only two-node Core/UDP experiment. This does not alter the adapter. */
#include <uim/core_messaging.h>
#include <uim/zephyr_pool.h>
#include <uim/zephyr_runtime.h>
#include <uim/zephyr_udp.h>
#include <zephyr/kernel.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/ieee802154_mgmt.h>
#include <zephyr/sys/printk.h>
#include "ipv6.h" /* Test-only static neighbor setup, as in Zephyr UDP tests. */
#include <errno.h>
#include <string.h>

#define LOC_A UINT64_C(0x55494d0000000001)
#define LOC_B UINT64_C(0x55494d0000000002)
#ifdef C1B_ROLE_A
#define LOCAL LOC_A
#define PEER LOC_B
#define LOCAL_TEXT "fd00:1::a"
#define PEER_TEXT "fd00:1::b"
#define SHORT_ADDR 1
#else
#define LOCAL LOC_B
#define PEER LOC_A
#define LOCAL_TEXT "fd00:1::b"
#define PEER_TEXT "fd00:1::a"
#define SHORT_ADDR 2
#endif
#if (defined(C1B_ROLE_A) && !defined(C1B_REVERSE)) || \
    (defined(C1B_ROLE_B) && defined(C1B_REVERSE))
#define C1B_INITIATOR 1
#endif
static uint8_t region[CONFIG_UIM_CORE_HEAP_SIZE] __aligned(16);
static uim_zephyr_pool_record_t records[CONFIG_UIM_CORE_POOL_MAX_ALLOCS];
static uim_zephyr_pool_t pool;
static uim_zephyr_udp_t udp;
#ifdef C1B_TX_OBSERVE
extern void c1b_tx_observe_dump(void);
#endif
#ifdef C1B_MAC_OBSERVE
extern void c1b_mac_dump(void);
#endif
extern void c1b_resources_sample(void);
extern void c1b_resources_dump(void);
extern void c1b_pre12_ack_dump(void);
#ifdef C1B_FRAG_OBSERVE
extern void c1b_frag_dump(void);
#endif
static atomic_t done, failed, received;
#ifdef C1B_TRACE_WINDOW
atomic_t c1b_trace_active;
#endif
#ifdef C1B_READY_BARRIER
/* Renode test controller releases both initialized nodes together. */
volatile uint32_t c1b_start_gate;
#endif
#ifdef C1B_CONCURRENT_CONTINUOUS
static uint64_t peer_generation;
#endif
#ifndef C1B_PAYLOAD_SIZE
#define C1B_PAYLOAD_SIZE 128
#endif
static uint8_t payload[C1B_PAYLOAD_SIZE];

#ifdef C1B_PERF
extern void c1b_perf_begin(void);
extern void c1b_perf_end(void);
extern void c1b_perf_dump(void);
extern void c1b_perf_send(uint64_t sequence, uint32_t start, uint32_t end, int rc);
extern void c1b_perf_receive(uint64_t sequence);
#endif

static uim_status_t send_message(uim_core_runtime_t *rt, uint32_t type,
                                 const void *buf, size_t size,
                                 uim_core_message_id_v1_t *id)
{
#ifdef C1B_PERF
    uint32_t start = k_cycle_get_32();
#endif
    uim_status_t rc = uim_core_runtime_message_send(rt, PEER, type, buf, size, id);
#ifdef C1B_PERF
    c1b_perf_send(rc == UIM_OK ? id->sequence : 0, start, k_cycle_get_32(), rc);
#endif
    return rc;
}

static void *allocate(void *ctx, size_t size, size_t align)
{ return uim_zephyr_pool_alloc(ctx, size, align); }
static void deallocate(void *ctx, void *p, size_t size, size_t align)
{ (void)uim_zephyr_pool_free(ctx, p, size, align); }
static void started(uim_core_t *core, uim_core_runtime_t *rt, uint64_t gen, void *ctx)
{
    ARG_UNUSED(core); ARG_UNUSED(gen); ARG_UNUSED(ctx);
#if defined(C1B_INITIATOR) || defined(C1B_SIMULTANEOUS)
    uim_core_message_id_v1_t id;
    if (send_message(rt, 90, payload, sizeof(payload), &id) != UIM_OK)
        atomic_set(&failed, 1);
#else
    ARG_UNUSED(rt);
#endif
}
static uint32_t service(uim_core_runtime_t *rt, uint64_t gen, uint32_t budget, void *ctx)
{
    uint32_t n = uim_zephyr_udp_service(rt, gen, budget, ctx);
    uim_core_message_view_v1_t view = {.struct_size = sizeof(view),
                                      .abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1};
    uint8_t buf[C1B_PAYLOAD_SIZE]; uint64_t size = 0;
    uim_status_t rc = uim_core_runtime_message_receive(rt, &view, buf, sizeof(buf), &size);
    if (rc == UIM_OK) {
#ifdef C1B_PERF
        c1b_perf_receive(view.sequence);
#endif
        if (view.source_address != PEER || size != sizeof(buf) || memcmp(buf, payload, sizeof(buf))) {
            atomic_set(&failed, 1);
        } else {
            atomic_inc(&received);
#ifdef C1B_CONCURRENT_CONTINUOUS
#ifdef C1B_TRACE_WINDOW
            atomic_set(&c1b_trace_active, atomic_get(&received) >= 3 &&
                       atomic_get(&received) < 7);
#endif
            if (!peer_generation) peer_generation = view.session_generation;
            if (view.message_type != 90 || !peer_generation ||
                view.session_generation != peer_generation ||
                view.sequence != (uint64_t)atomic_get(&received) ||
                atomic_get(&received) > 20) {
                atomic_set(&failed, 1);
            } else if (atomic_get(&received) == 20) {
#ifdef C1B_PERF_ALTERNATING
#ifndef C1B_INITIATOR
                uim_core_message_id_v1_t id;
                if (send_message(rt, 90, buf, size, &id) != UIM_OK)
                    atomic_set(&failed, 1);
                else
#endif
#endif
                atomic_set(&done, 1);
            } else {
                uim_core_message_id_v1_t id;
                if (send_message(rt, 90, buf, size, &id) != UIM_OK)
                    atomic_set(&failed, 1);
            }
#else
            if (atomic_get(&received) > 1) atomic_set(&failed, 1);
#ifdef C1B_SIMULTANEOUS
            if (view.message_type != 90 || atomic_get(&received) != 1)
                atomic_set(&failed, 1);
            else atomic_set(&done, 1);
#elif defined(C1B_INITIATOR)
            if (view.message_type != 91) atomic_set(&failed, 1);
            else atomic_set(&done, 1);
#else
            uim_core_message_id_v1_t id;
            if (view.message_type != 90 ||
                send_message(rt, 91, buf, size, &id) != UIM_OK)
                atomic_set(&failed, 1);
            else atomic_set(&done, 1);
#endif
#endif
        }
        ++n;
    } else if (rc != UIM_CORE_RUNTIME_ERR_EMPTY) atomic_set(&failed, 1);
    return n;
}
int main(void)
{
    printk("C1B_NODE role=%s node_id=%016llx source_sha=worktree\n",
#ifdef C1B_ROLE_A
           "A", (unsigned long long)LOCAL
#else
           "B", (unsigned long long)LOCAL
#endif
    );
    printk("C1B_SIZE payload=%u core_frame=%u udp_datagram=%u\n",
           (unsigned int)sizeof(payload), (unsigned int)(sizeof(payload) + 56U),
           (unsigned int)(sizeof(payload) + 56U));
    struct net_if *iface = net_if_get_default();
    struct in6_addr local, peer, prefix;
    uint16_t pan = 0xcafe, channel = 26, addr = SHORT_ADDR;
    uim_zephyr_udp_ipv6_peer_t p = {.locator = PEER, .port_host_order = 42422};
    uim_zephyr_udp_ipv6_config_t u = {.local_locator = LOCAL,
        .local_port_host_order = 42422, .peers = &p, .peer_count = 1};
    uim_zephyr_runtime_config_t cfg = {0};
    uint64_t gen; uim_status_t status;
    if (!iface || net_addr_pton(AF_INET6, LOCAL_TEXT, &local) ||
        net_addr_pton(AF_INET6, PEER_TEXT, &peer)) return 1;
    (void)net_if_down(iface);
    if (net_mgmt(NET_REQUEST_IEEE802154_SET_PAN_ID, iface, &pan, sizeof(pan)) ||
        net_mgmt(NET_REQUEST_IEEE802154_SET_CHANNEL, iface, &channel, sizeof(channel)) ||
        net_mgmt(NET_REQUEST_IEEE802154_SET_SHORT_ADDR, iface, &addr, sizeof(addr)) ||
        net_mgmt(NET_REQUEST_IEEE802154_SET_ACK, iface, NULL, 0)) return 2;
    if (net_if_up(iface) || !net_if_ipv6_addr_add(iface, &local, NET_ADDR_MANUAL, 0)) return 3;
    prefix = local; memset(&prefix.s6_addr[8], 0, 8);
    if (!net_if_ipv6_prefix_add(iface, &prefix, 64, 0)) return 4;
    static uint8_t peer_mac[2] = {0, 0};
    peer_mac[1] = SHORT_ADDR == 1 ? 2 : 1;
    struct net_linkaddr ll = {.addr = peer_mac, .len = 2, .type = NET_LINK_IEEE802154};
    if (!net_ipv6_nbr_add(iface, &peer, &ll, false, NET_IPV6_NBR_STATE_STATIC)) return 9;
    memcpy(u.local_address, &local, 16); memcpy(p.address, &peer, 16);
    for (unsigned int i = 0; i < sizeof(payload); ++i) payload[i] = (uint8_t)(i * 31U + 7U);
    if (uim_zephyr_udp_open_ipv6(&udp, &u) || uim_zephyr_udp_set_time_domain(&udp, 1)) return 5;
    uim_zephyr_pool_init(&pool, region, sizeof(region), records, ARRAY_SIZE(records));
    cfg.allocator = (uim_allocator_v1_t){.struct_size = sizeof(cfg.allocator),
        .abi_version = UIM_ABI_VERSION_1, .context = &pool, .allocate = allocate,
        .deallocate = deallocate, .instance_budget_bytes = sizeof(region)};
    cfg.core.struct_size = sizeof(cfg.core); cfg.core.abi_version = UIM_ABI_VERSION_1;
    cfg.runtime.struct_size = sizeof(cfg.runtime);
    cfg.runtime.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    cfg.runtime.event_capacity = CONFIG_UIM_ZEPHYR_EVENT_CAPACITY;
    cfg.runtime.max_event_payload_bytes = 64; cfg.runtime.timer_capacity = 4;
    cfg.runtime.operation_capacity = 8; cfg.runtime.completion_capacity = 4;
    cfg.runtime.max_request_bytes = CONFIG_UIM_ZEPHYR_MAX_REQUEST_BYTES;
    cfg.runtime.max_result_bytes = CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES;
    cfg.runtime.time_domain_id = 1; cfg.prepare = uim_zephyr_udp_prepare;
    cfg.started = started; cfg.transport_service = service;
    cfg.transport_work_budget = 3; cfg.context = &udp;
#if defined(C1B_INITIATOR) && !defined(C1B_SIMULTANEOUS) && !defined(C1B_PERF_ALTERNATING)
    k_sleep(K_SECONDS(2));
#endif
#ifdef C1B_READY_BARRIER
    printk("C1B_READY role=%s\n",
#ifdef C1B_ROLE_A
           "A"
#else
           "B"
#endif
    );
    while (!c1b_start_gate) {
        k_sleep(K_MSEC(1));
    }
#endif
#ifdef C1B_PERF
    c1b_perf_begin();
#endif
    if (uim_zephyr_runtime_start(&cfg, &gen)) return 6;
#ifdef C1B_CONCURRENT_CONTINUOUS
#ifdef C1B_PERF
    /* Bound stalled experiments without changing any transmission pacing. */
    int last_count = atomic_get(&received);
    int64_t last_progress = k_uptime_get();
    for (int i = 0; i < 1800 && !atomic_get(&failed) && !atomic_get(&done); ++i) {
        k_sleep(K_MSEC(100));
        int current = atomic_get(&received);
        if (current != last_count) {
            last_count = current;
            last_progress = k_uptime_get();
        } else if (k_uptime_get() - last_progress >= 15000) {
            atomic_set(&failed, 1);
            printk("C1B_PERF_STALL received=%d\n", current);
        }
    }
#else
    for (int i = 0; i < 18000 && !atomic_get(&failed) && !atomic_get(&done); ++i)
        k_sleep(K_MSEC(10));
#endif
#ifdef C1B_PERF
    c1b_perf_end();
#endif
    k_sleep(K_SECONDS(2)); /* Allow the peer to finish its final receive. */
    printk("C1B_EXCHANGES count=%d expected=20\n", (int)atomic_get(&received));
#else
    for (int i = 0; i < 800 && !atomic_get(&failed); ++i) k_sleep(K_MSEC(10));
#endif
#ifdef C1B_TRACE_WINDOW
    atomic_clear(&c1b_trace_active);
    printk("C1B_TRACE_WINDOW receive_range=3..6\n");
#endif
#ifdef C1B_TX_OBSERVE
    printk("C1B_UDP sent=%d send_errors=%d delivered=%d rejected=%d\n",
           (int)atomic_get(&udp.sent_to_socket), (int)atomic_get(&udp.send_errors),
           (int)atomic_get(&udp.delivered_frames), (int)atomic_get(&udp.rejected_frames));
    c1b_tx_observe_dump();
#endif
    c1b_resources_sample();
    (void)uim_zephyr_runtime_request_stop();
    if (uim_zephyr_runtime_join(K_SECONDS(5), &status)) return 7;
    (void)uim_zephyr_udp_close(&udp);
#ifdef C1B_MAC_OBSERVE
    c1b_mac_dump();
#endif
#ifdef C1B_STAGE_TIMING
    extern void c1b_stage_dump(void);
    c1b_stage_dump();
#endif
#ifdef C1B_CCA_CAUSAL
    extern void c1b_cca_causal_dump(void);
    c1b_cca_causal_dump();
#endif
#ifdef C1B_PERF
    c1b_perf_dump();
#endif
#ifdef C1B_CONTENTION_TRACE
    extern void c1b_contention_dump(void);
    c1b_contention_dump();
#endif
    c1b_resources_dump();
    c1b_pre12_ack_dump();
#ifdef C1B_FRAG_OBSERVE
    c1b_frag_dump();
#endif
#ifdef C1B_MAC_COUNTS
    extern void c1b_mac_counts_dump(void);
    c1b_mac_counts_dump();
#endif
#ifdef C1B_SCHED_CAUSES
    extern void c1b_sched_causes_dump(void);
    c1b_sched_causes_dump();
#endif
#ifdef CONFIG_IEEE802154_NRF5_REQUEST_TRACE
    printk("C1B_UDP sent=%d send_errors=%d delivered=%d rejected=%d\n",
           (int)atomic_get(&udp.sent_to_socket), (int)atomic_get(&udp.send_errors),
           (int)atomic_get(&udp.delivered_frames), (int)atomic_get(&udp.rejected_frames));
    extern void nrf5_request_trace_dump(void);
    nrf5_request_trace_dump();
#endif
    printk("C1B_WIRELESS_RESULT done=%d failed=%d status=%d received=%d\n",
           (int)atomic_get(&done), (int)atomic_get(&failed), (int)status,
           (int)atomic_get(&received));
    return atomic_get(&done) && !atomic_get(&failed) && status == UIM_OK ? 0 : 8;
}
