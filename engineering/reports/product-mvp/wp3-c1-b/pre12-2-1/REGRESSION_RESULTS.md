# 回归结果

候选外设专项 31/31、时钟专项 9/9 通过。随后新增 RADIO/EGU/PPI/TIMER 触发链测试，首次 1/2，原因是 80 µs 等待不足以覆盖默认 RADIO ramp；仅修正测试等待为 400 µs 后 2/2 通过。测试验证最终事件到达，尚未验证精确时延与全部竞争情况。日志见 evidence/build-checks/。

正常 HAL 双节点候选 512 B 未达到连续 10 次成功。诊断变体出现成功 ACK/FRAGN 样本，不能证明正常固件稳定。候选 K 的 TEMP 工作队列系统回归 1/1 通过，UART 为 fetch=0 sentinel=1 submit=1,1，见 evidence/workqueue。本轮未重复完整 TEMP 专项，未完成候选全套工作队列、丢 ACK 后恢复及 1080 B 连续多帧专项验收。未以历史测试替代本轮验证。

真实 RF 未测试。软件仿真成功不等于硬件通信通过。独立评审 BLOCKED，详见 REVIEW.md。
