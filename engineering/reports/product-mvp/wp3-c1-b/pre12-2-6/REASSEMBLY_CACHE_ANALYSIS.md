# 多节点交付缺口与重组缓存

固定长度窗口和独立接收线程消除了两个测试偏差，仍复现交付缺口。各节点在 gate 唤醒后各自开始等长窗口，起点可能相差调度 tick。窗口记录实际毫秒数，运行器拒绝超出配置值 2 秒容差的结果。发送调用返回成功仅表示 UDP 接受。

在 Zephyr 3.7.0 的 ieee802154_6lo_fragment.c 中，默认重组缓存大小为 1，缓存键为 datagram size 和 tag。未完成的缓存条目可占用到 5 秒超时。新 tag 找不到空条目时，set_reass_cache 失败，fragment_add_to_cache 返回 NET_DROP。

带锁测试轨迹中的 cache1、mixed、seed 1005、N4，size 560、tag 1 的偏移 0、14、27 被接纳，未出现完成事件。接下来的 tag 2 首片返回 NET_DROP。对应原始 UART 保存在 evidence.zip 的 multi-results-event-direct-6-paced-socket-rxthread-fixed-window-reass-cache1-locked/mixed-1005/。N2 同次运行也观测到未完成的 size 1128、tag 7 后 tag 8 首片被拒绝。对合法首片结合源码可确认缓存占用引发后续拒绝。此观测说明部分持续缺口可由重组缓存放大，尚不能解释最初缺片的底层原因。

测试专用 cache4.conf 将缓存由 1 增为 4，未改 6LoWPAN 算法或生产默认。两个 ELF 的 cache 符号分别为 64 和 256 B，静态增加 192 B。确定性 ztest 使用两个不同 tag 的不完整数据报，容量 1 时第二个被拒绝，容量 4 时接纳。该测试不能证明多发送端隔离或完整无线重组。

同一带锁 trace 的 cache4、seed 1005 未见合法分片的 NET_DROP，但仍观察到未完成的分片组。扩大缓存能够减轻级联丢弃，无法补回最初缺片。对照的发送时序会因探针改变。需要结合被动空口日志、MAC 结果和重组轨迹继续区分发送失败、接收未达及重组限制。未证明该容量足以达到产品公平性目标。生产参数保持原样。

## 发送端分配失败

在 cache4、seed 1002 的帧轨迹中，N1 → N2 的 size 1128、tag 4、offset 944 对应 CSMA 返回 -12。Zephyr errno 定义为 ENOMEM。该驱动的发送成功回调处理进入 handle_ack，分配 ACK 的 RX net_pkt 失败会返回 ENOMEM。后续分片发送因此停止。空口轨迹只覆盖此前的分片。

独立的 pool24 测试捕获到 N4 → N1、size 1128、tag 3、offset 840 的 CSMA -ENOMEM，同时 RX 分配失败轨迹记录 size 3、slab_free 0、buf_free 18。用该 ELF 的 addr2line 将 caller 0x9612 映射到 ieee802154_nrf5.c 的 handle_ack 分配点。该样本证明 ACK 处理需要的包描述符耗尽，剩余数据缓冲仍存在。计数在失败返回后采样，完整原始记录和 ELF 哈希见 evidence.zip。

因此分别测试只增加 RX 描述符至 48 和同时增加描述符及数据缓冲的候选。仅增加描述符的候选保持 RX 数据缓冲 48 不变。ELF 符号显示描述符池由 1632 B 增至 3264 B，静态增加 1632 B。cache4 另增加 192 B。生产默认和驱动 ACK 行为均保持原样。

被动 Renode 空口记录表示各接收 RADIO 的观测，CSMA 记录表示一次信道访问调用结果，无法单独证明每一次实际发射。重组 trace 按 size/tag 匹配，未包含源地址，存在碰撞歧义。只有完整且无丢失的轨迹可用于候选关联。探针改变时序，须结合无探针重复结果。

## 资源修正后的剩余失败

pkt48 的带轨迹样本中 RX 分配失败数为零。seed 1005 的 N3 → N4、size 560、tag 16、offset 528 先返回 ENOMSG，再返回 EBUSY。驱动将 INVALID_ACK 或 NO_ACK 映射为 ENOMSG，无法区分这两种情况。随后重新进入 CSMA，真实 BUSY 达到既有预算后返回 EBUSY。外层仅对 ENOMSG 使用已有 ACK 重试预算，EBUSY 直接返回，后续分片停止。未增加重试次数或将 BUSY 伪装成成功。

这些样本表明资源修正后仍可能发生协议允许的信道接入失败。单次失败是否由实际干扰、模拟信道竞争或其他更底层因素导致，现有轨迹不能完全区分。若产品要求数据报在这类失败后仍可靠交付，需要明确上层恢复及延迟预算；本轮不修改 Core、Wire 或产品通信逻辑。
