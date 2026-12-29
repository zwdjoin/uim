# 实验修复

组合 CCA/TX、独立请求拒绝恢复、显式驱动能力回退与竞争反馈均位于隔离 Zephyr 补丁。真实 BUSY、ACK 超时与未知错误保持不同处理。补丁应用顺序见 BASELINE.md。

没有修改 UIM Core、Wire Format、正式 Nordic HAL 或 Renode RADIO。固定窗口和自适应候选仅用于实验，生产默认不启用。实际硬件与功耗尚未验证。
