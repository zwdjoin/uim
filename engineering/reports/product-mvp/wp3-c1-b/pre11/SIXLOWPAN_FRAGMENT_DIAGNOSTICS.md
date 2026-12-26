# 6LoWPAN Fragment 诊断

测试侧 hook 在 Zephyr fragment dispatch 入口/返回处记录 direction、datagram size、tag、offset、net_buf 输入长度、dispatch verdict 和输出长度；未修改 Zephyr 生产源。MAC parser 离线解析 FRAG1/FRAGN header，再用端点、size、tag、offset 与接收 hook 关联。

最终 Renode 运行的 512 B 和 1080 B Core Frame（分别为 456 B、1024 B 应用 payload，56 B Core header）在 B 节点各观测到一个 FRAG1，size 分别 560 和 1128，tag 1、offset 0；无 FRAGN。Zephyr dispatch 返回值表示当前 fragment 是否形成完整 datagram，不能单凭 FRAG1 verdict=0 推断重组失败或成功。现有 instrumentation 不暴露重组 byte ranges/timeout/duplicate terminal state；这些验收项仍 INCOMPLETE/BLOCKED。

56 B Core Frame 为 0 B 应用 payload、UDP datagram 56 B，未分片且双向 Core/UDP 收发完成；MAC ACK 仍失败。
