/* Test image only. Wrappers preserve return values and errno. No I/O occurs
 * while recording. A full ring drops new events and invalidates the trace. */
#include <uim/core_messaging.h>
#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include <string.h>

#ifdef C1B_TRACE_WINDOW
#include <zephyr/sys/atomic.h>
extern atomic_t c1b_trace_active;
#endif
#define CAPACITY 64
struct event {
    uint32_t cycle, hash, frame_hash, length;
    uint64_t source, destination, session, sequence;
    int32_t result, error;
    uint16_t local_port, peer_port;
    uint8_t local[16], peer[16], stage;
};
static struct event ring[CAPACITY];
static struct k_spinlock lock;
static uint32_t used, dropped, peak;
static bool frozen;

static uint32_t hash_bytes(const void *p, size_t n)
{
    const uint8_t *b = p;
    uint32_t h = 2166136261U;
    for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 16777619U;
    return h;
}
static uint64_t be64(const uint8_t *p)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | p[i];
    return v;
}
static void save(struct event *e)
{
#ifdef C1B_TRACE_WINDOW
    if (!atomic_get(&c1b_trace_active)) return;
#endif
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (frozen) { k_spin_unlock(&lock, key); return; }
    e->cycle = k_cycle_get_32();
    if (used == CAPACITY) ++dropped;
    else { ring[used++] = *e; if (used > peak) peak = used; }
    k_spin_unlock(&lock, key);
}
static int frame_event(struct event *e, const void *frame, size_t n)
{
    const uint8_t *p = frame;
    if (!p || n < 56 || memcmp(p, "UIM1", 4)) return 0;
    e->length = n;
    e->source = be64(p + 16); e->destination = be64(p + 24);
    e->session = be64(p + 32); e->sequence = be64(p + 40);
    e->hash = hash_bytes(p + 56, n - 56);
    e->frame_hash = hash_bytes(p, n);
    return 1;
}
static void endpoint(uint8_t addr[16], uint16_t *port, const struct sockaddr *sa)
{
    if (sa && sa->sa_family == AF_INET6) {
        const struct sockaddr_in6 *a = (const struct sockaddr_in6 *)sa;
        memcpy(addr, &a->sin6_addr, 16); *port = ntohs(a->sin6_port);
    }
}
static void local_endpoint(struct event *e, int fd)
{
    struct sockaddr_storage a; socklen_t len = sizeof(a);
    if (zsock_getsockname(fd, (struct sockaddr *)&a, &len) == 0)
        endpoint(e->local, &e->local_port, (struct sockaddr *)&a);
}
extern uim_status_t __real_uim_core_runtime_message_send(uim_core_runtime_t *, uint64_t,
    uint32_t, const void *, uint64_t, uim_core_message_id_v1_t *);
uim_status_t __wrap_uim_core_runtime_message_send(uim_core_runtime_t *rt, uint64_t dst,
    uint32_t type, const void *p, uint64_t n, uim_core_message_id_v1_t *id)
{
    uim_status_t rc = __real_uim_core_runtime_message_send(rt, dst, type, p, n, id);
    struct event e = {.stage = 1, .result = rc, .destination = dst, .length = n};
    if (rc == UIM_OK && id) {
        e.source = id->source_address; e.session = id->session_generation;
        e.sequence = id->sequence; e.hash = hash_bytes(p, n); save(&e);
    } else if (rc != UIM_OK) {
        /* The ID is not valid on failure. Preserve status and destination. */
        e.stage = 8;
        if (p && n <= UIM_CORE_MESSAGE_MAX_PAYLOAD_V1) e.hash = hash_bytes(p, n);
        save(&e);
    }
    return rc;
}
extern uim_status_t __real_uim_core_runtime_message_deliver_at(uim_core_runtime_t *,
    const void *, uint64_t, const uim_time_point_v1_t *);
uim_status_t __wrap_uim_core_runtime_message_deliver_at(uim_core_runtime_t *rt,
    const void *p, uint64_t n, const uim_time_point_v1_t *at)
{
    uim_status_t rc = __real_uim_core_runtime_message_deliver_at(rt, p, n, at);
    struct event e = {.stage = 4, .result = rc};
    if (frame_event(&e, p, n)) save(&e);
    return rc;
}
extern uim_status_t __real_uim_core_runtime_message_receive(uim_core_runtime_t *,
    uim_core_message_view_v1_t *, void *, uint64_t, uint64_t *);
uim_status_t __wrap_uim_core_runtime_message_receive(uim_core_runtime_t *rt,
    uim_core_message_view_v1_t *v, void *p, uint64_t cap, uint64_t *n)
{
    uim_status_t rc = __real_uim_core_runtime_message_receive(rt, v, p, cap, n);
    if (rc == UIM_OK && v && n && *n <= cap) {
        struct event e = {.stage = 5, .result = rc, .source = v->source_address,
          .destination = v->destination_address, .session = v->session_generation,
          .sequence = v->sequence, .length = *n, .hash = hash_bytes(p, *n)};
        save(&e);
    }
    return rc;
}
extern ssize_t __real_z_impl_zsock_sendto(int, const void *, size_t, int,
                                         const struct sockaddr *, socklen_t);
ssize_t __wrap_z_impl_zsock_sendto(int fd, const void *p, size_t n, int flags,
                                  const struct sockaddr *dst, socklen_t len)
{
    ssize_t rc = __real_z_impl_zsock_sendto(fd, p, n, flags, dst, len);
    int error = errno;
    struct event e = {.stage = 2, .result = rc, .error = rc < 0 ? error : 0};
    if (frame_event(&e, p, n)) {
        if (rc < 0) e.stage = 6;
        local_endpoint(&e, fd); endpoint(e.peer, &e.peer_port, dst); save(&e);
    }
    errno = error; return rc;
}
extern ssize_t __real_z_impl_zsock_recvfrom(int, void *, size_t, int,
                                           struct sockaddr *, socklen_t *);
ssize_t __wrap_z_impl_zsock_recvfrom(int fd, void *p, size_t n, int flags,
                                    struct sockaddr *src, socklen_t *len)
{
    ssize_t rc = __real_z_impl_zsock_recvfrom(fd, p, n, flags, src, len);
    int error = errno;
    struct event e = {.stage = 3, .result = rc, .error = rc < 0 ? error : 0};
    if (rc < 0) {
        /* No datagram identity exists for a failed receive. */
        e.stage = 7;
        local_endpoint(&e, fd);
        save(&e);
    } else if (rc > 0 && frame_event(&e, p, rc)) {
        local_endpoint(&e, fd);
        if (src && len && *len >= sizeof(struct sockaddr_in6))
            endpoint(e.peer, &e.peer_port, src);
        save(&e);
    }
    errno = error; return rc;
}
extern int __real_main(void);
int __wrap_main(void)
{
    int rc = __real_main();
    k_spinlock_key_t key = k_spin_lock(&lock);
    frozen = true;
    k_spin_unlock(&lock, key);
#ifdef C1B_COMBINED
    extern void c1b_radio_freeze(void);
    c1b_radio_freeze();
    extern void c1b_frag_freeze(void);
    c1b_frag_freeze();
#endif
    printk("C1B_TRACE_BEGIN capacity=%u peak=%u dropped=%u count=%u rc=%d\n",
           CAPACITY, peak, dropped, used, rc);
    for (uint32_t i = 0; i < used; ++i) {
        const struct event *e = &ring[i];
        printk("C1B_EVENT i=%u cycle=%u stage=%u src=%llu dst=%llu gen=%llu seq=%llu len=%u hash=%u framehash=%u rc=%d errno=%d localport=%u peerport=%u local=",
          i, e->cycle, e->stage, e->source, e->destination, e->session, e->sequence,
          e->length, e->hash, e->frame_hash, e->result, e->error, e->local_port, e->peer_port);
        for (int j = 0; j < 16; ++j) printk("%02x", e->local[j]);
        printk(" peer=");
        for (int j = 0; j < 16; ++j) printk("%02x", e->peer[j]);
        printk("\n");
    }
    printk("C1B_TRACE_END count=%u dropped=%u\n", used, dropped);
#ifdef C1B_COMBINED
    extern void c1b_radio_dump(void);
    extern void c1b_frag_dump(void);
    c1b_frag_dump();
    c1b_radio_dump();
#endif
    return rc;
}
