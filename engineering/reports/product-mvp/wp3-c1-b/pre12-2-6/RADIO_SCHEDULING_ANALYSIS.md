# RADIO 调度

原先独立 CCA 完成后再发 DIRECT TX，期间状态可变化。实验使用 nRF5 已有 TX_MODE_CCA 请求，让驱动负责 CCA 到 TX 的转换。没有终止正常 RX/ACK，也没有修改 HAL 或 Renode 模型。

RX PSDU 与 TX_ACK 的已捕获拒绝发生于 CCA 前。驱动返回的同步布尔值不含精确拒绝原因。异步 TIMESLOT 与 ABORTED 保留为错误，未把它们当成信道忙。尚未证明全部事件的释放时刻、队列占用或物理硬件行为。
