# 根因与授权范围

结论 C，Zephyr Socket 实现缺陷。UIM IPv4/IPv6 UDP Adapter 使用 zsock_recvfrom，未请求或解析 ancillary 数据，见 platforms/zephyr/src/udp.c。无需修改 Adapter。

基线 Zephyr v3.7.0，36940db938a8f4a1e919496793ed439850a221c2。原始 PRE6 日志见 diagnostics/verify/evidence/regression/pre6.uart.log，短控制区输入 35 B，recvmsg 返回 14 B，flags=0、CTRUNC=0、保护区 1 B 被改写。实际对象分配 256 B，未越出对象。完整 CMSG_LEN 为 36 B。测试启用 IPV6_RECVPKTINFO，控制区按 CMSG_LEN(sizeof(in6_pktinfo))-1 构造。

subsys/net/lib/sockets/sockets.c 中 zsock_recvmsg_ctx 调用 zsock_recv_dgram，add_pktinfo 调用 insert_pktinfo。后者仅比较 msg_controllen 与 payload 长度，忽略控制头及已占用空间。写头和数据后返回成功，调用者未设置 MSG_CTRUNC。

本次授权仅修复该函数的控制消息空间检查和安全遍历。保留数据报返回值以及现有调用者的截断标志处理。

本轮新复现同时覆盖已有控制消息后剩余空间不足，以及 IPv4 短控制区。修复前扩展套件 17/20，三个失败分别是 short_payload、occupied_short_control、ipv4_short_control。原 12 项仍为 11/12。修复后 20/20。
