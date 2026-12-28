## 最新持续验证与交付状态

保留 ACK、CCA、CSMA-CA、有界重试及 PRE12.2.3 去重。未更改 Core API、Wire Format、IPv6 Adapter、Nordic HAL 或 Renode RADIO。双端就绪屏障只用于测试编排。实验窗口加大可能显著增加时延，保持默认关闭，需单独评估产品配置。PRE10 未启动。

---

## 历史记录

# 技术决策

- 保留 PRE12.2.3 ACK 重试、RX 去重、HAL 与 Renode 正式模型。
- 候选补丁从固定 Zephyr 基线导出，保留以便复核。IFS、睡眠、分片节奏、CCA/TX 合并及调度等待各自进行对照。
- 不以增大重试预算、关闭 ACK/CCA 或固定节点延迟换取通过。
- 无法确定调度拒绝全部原因时，不把 EIO 一律认定为信道忙。额外等待不具备通用性，暂不集成。
- 真实 RF 硬件验收独立于仿真。无双板证据，状态 BLOCKED_EXTERNAL_DEPENDENCY。
