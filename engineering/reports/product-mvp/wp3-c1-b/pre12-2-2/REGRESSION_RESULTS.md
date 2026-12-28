# 回归与通信结果

最终模型的总线、PPI、TIMER、RADIO、触发链及 TEMP 专项 48/48，0 skipped。TEMP 工作队列 Robot 1/1，UART 为 fetch=0 sentinel=1 submit=1,1。命令和输出见 evidence/final-overlap-tests.log、归档中的 workqueue-head。

最终正常 DLL SHA256 为 96c2f5d8a658ae40fb70b567b2fed324c14794928c91013f271ec91219beba3e。基础批次在第 7 次失败后停止。

| 场景 | 成功 | 失败 |
|---|---:|---:|
| 56 B | 2 | 1 |
| 512 B | 2 | 0 |
| 1080 B | 2 | 0 |

前一候选 airtime DLL 的基础 10/10，以及 CRC 前一候选的不同启动偏移 10/10 均为历史结果，不能替代最终版本验收。最终版本连续 20 次交换单次通过，双方 count=20。正式 10+10+10 验收未完成。

观测固件各一次 512/1080 B 通过，B 端分别记录 1 FRAG1 + 5 FRAGN 和 1 FRAG1 + 10 FRAGN，应用验证完整载荷。模型 Trace 记录 ACK TX、CRCOK 接收与 DSN 候选匹配分别 12/12/12 和 22/22/22。观测固件 B 的 RADIO 环形记录分别丢弃 70、167 条，不能用它证明完整逐帧 HAL 事件链。Trace 模型记录无覆盖。计数见 trace-counts.json。

受控丢 ACK 两次均失败。真实 nRF52840 双节点 RF 未测试。模型通过不代表硬件验收。
