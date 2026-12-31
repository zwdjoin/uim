# 真实硬件验收准备

状态 BLOCKED_EXTERNAL_DEPENDENCY。尚无本轮 nRF52840 双板 RF 证据。

使用两块独立 nRF52840，分别刷写同一经审核固件版本的 A/B 角色。记录 Git SHA、Zephyr/HAL SHA、配置和固件 SHA256、板卡编号、信道与 PAN。保持 ACK、CCA、CSMA-CA 开启。通过两路 UART 独立采集原始输出并记录运行编号。

先分别进行 56 B、512 B、1080 B 单向与双向测试，再执行同时发送、混合大小、连续交换和受控 ACK 丢失恢复。采集帧 DSN、分片 tag/offset、CCA、退避、TX、ACK 及重组结果。每次核对两端数据内容、交付次数和失败原因。按任务要求执行至少 30 次独立关键场景，保留所有失败。仿真通过不能替代 RF 验收。
