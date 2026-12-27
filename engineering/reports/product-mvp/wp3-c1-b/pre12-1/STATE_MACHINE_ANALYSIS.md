# ACK 与分片状态链

## TX / ACK 主链

`nrf_802154_core` 处理接收完成的 ACK 请求时调用 `nrf_802154_trx_transmit_ack(ack_buffer, ACK_IFS)`。HAL 接口注释定义 TIMER 必须处于运行状态，成功路径会异步报告 ACK started / transmitted；false 表示没有完成 arm，不会进入这些 callback。`ACK_IFS` 为 192 us；HAL early reject 条件 `delay_us <= TXRU_TIME + EVENT_LAT`，其中 40+23 us，因此本实验不命中该路径。

HAL 计算 CC1 ramp start，配置 TIMER/ PPI/FEM/RADIO；经过短延迟后检查 RADIO state。返回 false 的可执行类别为：过短 delay；以及此时 RADIO 不在预期 TXRU/TXREADY 状态。基线记录命中后者，证据为 `branch=4`, `radio_state=DISABLED`, `txready=0`, `timer_now` 已超过 `ramp_cc1`，无 ACK arm success callback。未发现此次运行命中低延迟路径。

RX 完成状态链：RADIO DISABLED → PPI channel 6 → EGU event 15 → PPI channel 8 → TIMER START。HAL `rxframe_finish()` 的注释明确 TIMER 再次启动以允许 `transmit_ack`。ACK arm 以该 TIMER 的计数和 CC1 排程。HAL false cleanup 关闭 ACK PPIs/FEM activation 并停用计时器，因此之后没有 ACK TX start/complete。

该结论依赖当前锁定 HAL 副本源码及探针记录。Probe 为固定容量 8 的 volatile 静态记录，在运行停止后打印；IRQ 路径不 printk、不分配、不加锁。Overflow 字段用于暴露溢出。它仍有静态内存与执行时序开销，Trace OFF/ON A/B 已覆盖其开关差异，但不能视为零扰动。

## CSMA 与发送结果

PRE11 已有 MAC 追踪显示发送经 CSMA/CCA 到 RADIO TX；ACK 未能进入预期接收/完成路径时，上层最终得到 NO_ACK。`NO_ACK` 是一次带 ACK 请求的 MAC 发送失败结果，不等价于 Core UDP 层未交换数据。该报告不改变 ACK、CSMA-CA、retry 或上层协议行为。

## 6LoWPAN 分片链

发送方的分片循环为每一片生成 fragment 后同步调用 IEEE 802.15.4 发送并检查返回码。首个 FRAG1 得到 NO_ACK 后，失败在循环内向上传播并结束本 datagram；控制流没有第二次调用 fragmenter，因此无 FRAGN 被创建。该策略是同步发送失败语义；本轮未发现/验证能透明恢复该状态的上层重试。应在 ACK 正常的判别条件下单独验证 FRAGN 生成与重组，不可把本轮未执行说成 FRAGN 算法缺陷。

## 56 B 与大包

56 B payload 路径无需 6LoWPAN 分片，Core/UDP 应用层双向交付可以发生；无线 MAC ACK 仍可能失败。512/1080 B 路径需要分片，首片 NO_ACK 即使应用最终看到部分动作，也不会走到后续 FRAGN。PRE11 的大包证据只有 FRAG1，不能推导为完整传输或分片重组成功。
