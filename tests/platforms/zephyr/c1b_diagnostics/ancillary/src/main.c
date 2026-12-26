#include <zephyr/ztest.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/net_ip.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>

static int tx = -1, rx = -1;
static int prefill;
static void cleanup(void *fixture)
{
    ARG_UNUSED(fixture);
    if (tx >= 0) zsock_close(tx);
    if (rx >= 0) zsock_close(rx);
    tx = rx = -1;
    prefill = 0;
}

/* Parse only complete, unambiguous pktinfo. Copy headers and payloads to
 * avoid assuming ancillary payload alignment. This is test-side validation.
 */
static int parse_pktinfo(const struct msghdr *msg)
{
    size_t offset = 0;
    int found = 0;
    if ((msg->msg_flags & ZSOCK_MSG_CTRUNC) || !msg->msg_control)
        return -1;
    while (offset < msg->msg_controllen) {
        struct cmsghdr h;
        size_t remaining = msg->msg_controllen - offset;
        if (remaining < sizeof(h)) return -1;
        memcpy(&h, (const uint8_t *)msg->msg_control + offset, sizeof(h));
        if (h.cmsg_len == 0) break;
        if (h.cmsg_len < CMSG_LEN(0) || h.cmsg_len > remaining) return -1;
        if (h.cmsg_level == IPPROTO_IPV6 && h.cmsg_type == IPV6_RECVPKTINFO) {
            if (h.cmsg_len != CMSG_LEN(sizeof(struct in6_pktinfo)) || found++)
                return -1;
        }
        size_t step = ALIGN_H(h.cmsg_len);
        if (step < h.cmsg_len) return -1;
        if (step > remaining) break; /* final message without padding */
        offset += step;
    }
    return found == 1 ? 0 : -1;
}

static const char data[] = "ancillary-test";
static void exercise(const char *name, size_t control_len, size_t data_len, int enabled,
                     int empty, int peek)
{
    tx = zsock_socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    rx = zsock_socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in6 dst = { .sin6_family = AF_INET6,
                               .sin6_port = htons(42423) };
    struct sockaddr_in6 src = { .sin6_family = AF_INET6 };
    union { struct cmsghdr align; unsigned char bytes[256]; } control;
    char buf[sizeof(data)] = {0};
    struct iovec iov = { .iov_base = buf, .iov_len = data_len };
    struct msghdr msg = {0};
    int opt = enabled;
    zassert_true(tx >= 0 && rx >= 0, "socket errno=%d", errno);
    zassert_equal(zsock_inet_pton(AF_INET6, "::1", &dst.sin6_addr), 1);
    src.sin6_addr = dst.sin6_addr;
    zassert_equal(zsock_bind(rx, (struct sockaddr *)&dst, sizeof(dst)), 0);
    zassert_equal(zsock_bind(tx, (struct sockaddr *)&src, sizeof(src)), 0);
    zassert_equal(zsock_setsockopt(rx, IPPROTO_IPV6, IPV6_RECVPKTINFO, &opt, sizeof(opt)), 0);
    size_t sent = empty ? 0 : sizeof(data) - 1;
    zassert_equal(zsock_sendto(tx, data, sent, 0, (struct sockaddr *)&dst,
                               sizeof(dst)), sent);
    memset(&control, 0xa5, sizeof(control));
    if (control_len) memset(control.bytes, 0, control_len);
    if (prefill && control_len >= sizeof(struct cmsghdr)) {
        struct cmsghdr *c = (struct cmsghdr *)control.bytes;
        c->cmsg_len = (prefill == 1 || prefill == 4) ? CMSG_LEN(sizeof(struct in6_pktinfo)) :
                      prefill == 2 ? control_len + 1 : 1;
        c->cmsg_level = IPPROTO_IPV6;
        c->cmsg_type = IPV6_RECVPKTINFO;
    }
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control_len ? control.bytes : NULL;
    msg.msg_controllen = control_len;
    errno = 0;
    ssize_t n = zsock_recvmsg(rx, &msg, ZSOCK_MSG_DONTWAIT | (peek ? ZSOCK_MSG_PEEK : 0));
    size_t guard_changed = 0;
    for (size_t i = control_len; i < sizeof(control.bytes); ++i)
        if (control.bytes[i] != 0xa5) ++guard_changed;
    printk("C1B_ANCILLARY case=%s enabled=%d sent=%zu recv=%zd input_control=%zu output_control=%zu flags=%d ctrunc=%d guard_changed=%zu errno=%d\n",
           name, enabled, sent, n, control_len, msg.msg_controllen, msg.msg_flags,
           !!(msg.msg_flags & ZSOCK_MSG_CTRUNC), guard_changed, errno);
    int parsed = parse_pktinfo(&msg);
    printk("C1B_ANCILLARY_PARSE case=%s result=%d\n", name, parsed);
    if (enabled && control_len >= CMSG_LEN(sizeof(struct in6_pktinfo)) && !prefill)
        zassert_equal(parsed, 0, "valid pktinfo rejected");
    else
        zassert_true(parsed < 0, "missing, truncated or duplicate pktinfo accepted");
    zassert_true(n >= 0, "recvmsg errno=%d", errno);
    size_t expected = sent < data_len ? sent : data_len;
    zassert_equal(n, expected);
    zassert_mem_equal(buf, data, expected);
    if (prefill) {
        if (prefill >= 2) zassert_true(msg.msg_flags & ZSOCK_MSG_CTRUNC,
                                      "invalid prefilled header must be rejected");
        unsigned int matches = 0;
        struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
        for (unsigned int i = 0; c && i < 8; ++i) {
            if (c->cmsg_len < sizeof(*c) || c->cmsg_len > msg.msg_controllen) break;
            if (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_RECVPKTINFO) ++matches;
            c = CMSG_NXTHDR(&msg, c);
        }
        printk("C1B_ANCILLARY_PREFILL mode=%d pktinfo_headers=%u flags=%d\n",
               prefill, matches, msg.msg_flags);
        if (prefill == 1) zassert_equal(matches, 2, "prefilled and returned pktinfo");
    } else if (enabled && control_len >= CMSG_LEN(sizeof(struct in6_pktinfo))) {
        struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
        zassert_not_null(c);
        zassert_equal(c->cmsg_level, IPPROTO_IPV6);
        zassert_equal(c->cmsg_type, IPV6_RECVPKTINFO);
        zassert_equal(c->cmsg_len, CMSG_LEN(sizeof(struct in6_pktinfo)));
        struct in6_pktinfo *info = (struct in6_pktinfo *)CMSG_DATA(c);
        zassert_mem_equal(&info->ipi6_addr, &dst.sin6_addr, sizeof(dst.sin6_addr));
        zassert_true(info->ipi6_ifindex > 0);
        if (control_len == CMSG_SPACE(sizeof(struct in6_pktinfo)))
            zassert_is_null(CMSG_NXTHDR(&msg, c), "duplicate returned pktinfo");
    } else if (enabled && control_len > 0) {
        zassert_true(msg.msg_flags & ZSOCK_MSG_CTRUNC, "missing control truncation");
    }
    zassert_equal(guard_changed, 0, "write beyond advertised control length");
    if (!enabled) zassert_equal(msg.msg_controllen, 0);
    if (control_len == 0) zassert_equal(msg.msg_controllen, 0);
    if (peek) {
        msg.msg_controllen = sizeof(control.bytes);
        msg.msg_flags = 0;
        zassert_equal(zsock_recvmsg(rx, &msg, ZSOCK_MSG_DONTWAIT), expected);
    }
    msg.msg_controllen = sizeof(control.bytes);
    errno = 0;
    zassert_equal(zsock_recvmsg(rx, &msg, ZSOCK_MSG_DONTWAIT), -1);
    zassert_true(errno == EAGAIN || errno == EWOULDBLOCK, "errno=%d", errno);
}
#define FULL CMSG_SPACE(sizeof(struct in6_pktinfo))
#define CASE(name, ctl, len, opt, empty, peek) \
 ZTEST(ancillary, name) { exercise(#name, ctl, len, opt, empty, peek); }
CASE(disabled, FULL, sizeof(data), 0, 0, 0)
CASE(enabled_exact, FULL, sizeof(data), 1, 0, 0)
CASE(no_control, 0, sizeof(data), 1, 0, 0)
CASE(one_byte_control, 1, sizeof(data), 1, 0, 0)
CASE(short_header, sizeof(struct cmsghdr)-1, sizeof(data), 1, 0, 0)
CASE(header_only, sizeof(struct cmsghdr), sizeof(data), 1, 0, 0)
CASE(short_payload, CMSG_LEN(sizeof(struct in6_pktinfo))-1, sizeof(data), 1, 0, 0)
CASE(exact_length, CMSG_LEN(sizeof(struct in6_pktinfo)), sizeof(data), 1, 0, 0)
CASE(extra_control, FULL+32, sizeof(data), 1, 0, 0)
CASE(empty_datagram, FULL, sizeof(data), 1, 1, 0)
CASE(short_data, FULL, 2, 1, 0, 0)
CASE(zero_data, FULL, 0, 1, 0, 0)
CASE(peek_then_receive, FULL, sizeof(data), 1, 0, 1)
ZTEST_SUITE(ancillary, NULL, NULL, NULL, cleanup, NULL);

/* Prefilled control buffers characterize Zephyr's handling of existing headers.
 * They do not represent additional kernel-generated pktinfo messages. */
ZTEST(ancillary, prefilled_pktinfo) {
    prefill = 1; exercise("prefilled_pktinfo", 2 * FULL, sizeof(data), 1, 0, 0);
}
ZTEST(ancillary, occupied_short_control) {
    prefill = 4;
    exercise("occupied_short_control", FULL + CMSG_LEN(sizeof(struct in6_pktinfo)) - 1,
             sizeof(data), 1, 0, 0);
}
ZTEST(ancillary, oversized_header) {
    prefill = 2; exercise("oversized_header", FULL, sizeof(data), 1, 0, 0);
}
ZTEST(ancillary, undersized_header) {
    prefill = 3; exercise("undersized_header", FULL, sizeof(data), 1, 0, 0);
}

/* Synthetic malformed/control-list inputs exercise the consumer parser only. */
ZTEST(ancillary, parser_control_lists)
{
    union { struct cmsghdr align; uint8_t bytes[128]; } control;
    struct msghdr msg = { .msg_control = control.bytes,
                          .msg_controllen = sizeof(control.bytes) };
    memset(&control, 0, sizeof(control));
    struct cmsghdr h = { .cmsg_len = CMSG_LEN(sizeof(struct in6_pktinfo)),
                        .cmsg_level = IPPROTO_IPV6, .cmsg_type = IPV6_RECVPKTINFO };
    memcpy(control.bytes, &h, sizeof(h));
    zassert_equal(parse_pktinfo(&msg), 0);
    msg.msg_flags = ZSOCK_MSG_CTRUNC;
    zassert_true(parse_pktinfo(&msg) < 0);
    msg.msg_flags = 0;
    memcpy(control.bytes + CMSG_SPACE(sizeof(struct in6_pktinfo)), &h, sizeof(h));
    zassert_true(parse_pktinfo(&msg) < 0, "duplicate");
    memset(&control, 0, sizeof(control));
    struct cmsghdr unrelated = { .cmsg_len = CMSG_LEN(0), .cmsg_level = SOL_SOCKET,
                                  .cmsg_type = 0x7fff };
    memcpy(control.bytes, &unrelated, sizeof(unrelated));
    memcpy(control.bytes + CMSG_SPACE(0), &h, sizeof(h));
    zassert_equal(parse_pktinfo(&msg), 0, "unrelated plus valid");
    msg.msg_controllen = sizeof(struct cmsghdr) - 1;
    zassert_true(parse_pktinfo(&msg) < 0, "short header");
    msg.msg_controllen = sizeof(control.bytes);
    h.cmsg_len = 1;
    memcpy(control.bytes, &h, sizeof(h));
    zassert_true(parse_pktinfo(&msg) < 0, "invalid length");
    h.cmsg_len = CMSG_LEN(sizeof(struct in6_pktinfo)) - 1;
    memcpy(control.bytes, &h, sizeof(h));
    zassert_true(parse_pktinfo(&msg) < 0, "short payload");
    h.cmsg_len = sizeof(control.bytes) + 1;
    memcpy(control.bytes, &h, sizeof(h));
    zassert_true(parse_pktinfo(&msg) < 0, "length exceeds buffer");
    printk("C1B_ANCILLARY_PARSER synthetic=PASS cases=8\n");
}

static void exercise_ipv4(int short_control)
{
    tx = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    rx = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    zassert_true(tx >= 0 && rx >= 0);
    struct sockaddr_in dst = { .sin_family = AF_INET, .sin_port = htons(42424) };
    zassert_equal(zsock_inet_pton(AF_INET, "127.0.0.1", &dst.sin_addr), 1);
    zassert_equal(zsock_bind(rx, (struct sockaddr *)&dst, sizeof(dst)), 0);
    int opt = 1;
    zassert_equal(zsock_setsockopt(rx, IPPROTO_IP, IP_PKTINFO, &opt, sizeof(opt)), 0);
    zassert_equal(zsock_sendto(tx, data, sizeof(data)-1, 0, (struct sockaddr *)&dst,
                              sizeof(dst)), sizeof(data)-1);
    union { struct cmsghdr align; uint8_t bytes[256]; } control;
    size_t control_len = short_control ? CMSG_LEN(sizeof(struct in_pktinfo)) - 1 :
                                         CMSG_SPACE(sizeof(struct in_pktinfo));
    memset(&control, 0xa5, sizeof(control));
    memset(control.bytes, 0, control_len);
    char buf[sizeof(data)] = {0};
    struct iovec iov = { .iov_base = buf, .iov_len = sizeof(buf) };
    struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1,
                          .msg_control = control.bytes, .msg_controllen = control_len };
    ssize_t n = zsock_recvmsg(rx, &msg, ZSOCK_MSG_DONTWAIT);
    size_t guard = 0;
    for (size_t i = control_len; i < sizeof(control.bytes); ++i)
        if (control.bytes[i] != 0xa5) ++guard;
    printk("C1B_ANCILLARY_IPV4 recv=%zd flags=%d control=%zu short=%d guard=%zu\n",
           n, msg.msg_flags, msg.msg_controllen, short_control, guard);
    zassert_equal(n, sizeof(data)-1);
    zassert_equal(guard, 0);
    if (short_control) {
        zassert_true(msg.msg_flags & ZSOCK_MSG_CTRUNC);
        return;
    }
    zassert_false(msg.msg_flags & ZSOCK_MSG_CTRUNC);
    struct cmsghdr *c = CMSG_FIRSTHDR(&msg);
    zassert_not_null(c);
    zassert_equal(c->cmsg_level, IPPROTO_IP);
    zassert_equal(c->cmsg_type, IP_PKTINFO);
    zassert_equal(c->cmsg_len, CMSG_LEN(sizeof(struct in_pktinfo)));
    struct in_pktinfo info;
    memcpy(&info, CMSG_DATA(c), sizeof(info));
    zassert_true(info.ipi_ifindex > 0);
}

ZTEST(ancillary, ipv4_pktinfo) { exercise_ipv4(0); }
ZTEST(ancillary, ipv4_short_control) { exercise_ipv4(1); }
