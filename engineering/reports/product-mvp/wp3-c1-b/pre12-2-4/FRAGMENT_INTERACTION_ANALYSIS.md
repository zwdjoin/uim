# 分片交互

56 B 与大包的差异在于 MAC 帧数量。实际帧数取决于压缩头和链路地址，需从事件 kind 1 的 size、tag、offset 核实。发送路径逐片同步调用 ieee802154_radio_send，遇到错误立即返回，后续分片不再提交。

kind 1 的 DSN、datagram size、tag 和 offset 可与 kind 5 的 DSN 和返回值比较。DSN 会回绕，线程和时间仅作辅助，当前观察还不足以证明所有跨节点 ACK 一一关联。未收到完整数据报时不能认定重组成功。

IFS 与随机分片节奏实验均未解决失败。未修改 6LoWPAN 重组算法，也没有增加上层重复交付机制。
