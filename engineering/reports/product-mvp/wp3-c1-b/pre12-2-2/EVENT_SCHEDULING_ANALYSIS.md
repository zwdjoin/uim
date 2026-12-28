# 事件调度

同一虚拟时间内的回调受队列、插入顺序和同步阶段影响。跨时间域事件在最近同步状态处理，相关入口是 Machine.HandleTimeDomainEvent 和 TimeSourceBase.ExecuteInSyncedState。未修改全局事件优先级。

PPI 相位问题由边沿测试复现。最终失败样本中，两个 CCAIDLE 和两个 TXREADY 分别相差约 20 µs 和 15.57 µs，不构成同周期顺序错误的证据。两端 CCA 完成时对方尚未发射。模型仍采用整帧投递及同步边界近似，未验证所有事件交错与实际硬件完全一致。

Trace OFF、ON、FILTERED 对照使用同一旧候选 DLL 与 ELF，512 B 分别 2/2、1/2、1/2，1080 B 各 1/1。ON 的失败运行耗时约 126 s，其他约 24–46 s。资源记录为子进程累计最高 RSS，不能当作每次峰值。编译与部分运行重叠，样本量有限，不能证明 Trace 是故障原因。Trace 代码增加事件写入与同步开销，影响时序的可能性保留。最终候选 Trace 对照未完整重做。

## 失败样本事件顺序

以样本 02 首次 ACK 请求数据 TX 为相对时间零点。时间为各节点本地刻度的近似对齐值，关联使用帧哈希及 DSN。

| 相对时间 | 事件 | 来源 | 实际顺序 | 硬件预期 |
|---|---|---|---|---|
| -70 µs | A CCAIDLE | 128 µs CCA 完成 | seq1198 | 当时无已知载波可判空闲 |
| -50 µs | B CCAIDLE | 128 µs CCA 完成 | seq1213 | 双方尚未开始发送 |
| 0 µs | A TXREADY/START | TXEN ramp 完成 | seq1253–1255 | 可发送 |
| 0 µs | B 收到帧通知 | Medium | seq1258，TXRU | TXRU 不能接收 |
| +15.57 µs | B TXREADY/START | B 已提交发送 | seq1259–1262 | CCA 后仍可能发生竞争 |
| +15.57 µs | A 收到帧通知 | Medium | seq1265，TX | TX 不能接收 |

模型不模拟实际 RF 干扰。该表说明模型状态和发送区间重叠，无法证明射频碰撞机制。未调整全局优先级。

旧 Trace 对照使用同一 DLL `835aa9250578d3aa` 开头的版本。各运行的完整 ELF、平台与 DLL 哈希见归档中 modes 的 results.json。不同模式的 CPU 用户态和系统态秒数、累计子进程 RSS 见 usage.json。
