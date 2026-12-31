# CCA 逐次追踪与突发公平性实验

状态 PARTIAL / BLOCKED。基线 d1ff3620811681c21e7292c8ee75ffd374fadfec。PR #141 保持 Draft / OPEN。

## 观察与边界

mixed-1006 的 slots 实验记录每次 radio CCA/TX 的返回值、DSN、帧头、退避槽数、实际等待和累计 BUSY/拒绝次数。每节点记录无丢失。N3 的一个失败分片依次收到五次 -16，NB 0 到 4，BE 6、7、8、8、8。驱动将 BUSY_CHANNEL 映射为 -EBUSY，将无有效 ACK 映射为 -ENOMSG，将未执行请求映射为 -EAGAIN 或 -EINTR。后者不应消耗 BUSY 预算。

该次记录中各节点 -16 的次数为 45、18、66、78，均落在其他节点成功或无 ACK 的发送操作时间窗内。时钟按仿真启动周期直接比较，操作窗口含等待和 ACK，不能将其视为精确的 RF 占用证明。各节点 BE=6 槽数均值分别为 32.2、29.1、32.8、30.9，未发现足以确认随机源异常的证据。请求追踪的旧 1024 条缓冲溢出，不能用它证明全程逐请求状态；新尝试记录也未捕获 RADIO 内部全部状态。

每个失败分片的发送循环随后退出，后续分片不发送。不能把所有缺包归于这条链，或将收到 ACK 等同于 UDP 交付。

## 候选

burst-fair-experiment.patch 在实验配置中按本地已发送空口时间限制连续突发，不改变 CCA、ACK 和重试次数。超过 8ms 债务时按 25% 补充率等待，单次最多 100ms。该候选仅为本地启发式，未证明跨节点公平，也未启用生产默认配置。

相同混合负载种子 1006、1012、1019 的接收数依次为 20/20/19/20、20/20/18/20、20/19/18/20。恢复场景依次为 20/20/20/20、20/19/20/20、20/19/19/19。候选未达到稳定交付，拒绝作为最终方案。未执行 30 次验收。原始记录见 burst-evidence.zip。

## 复现

在已应用 PRE12.2.6 event-retry 与 PRE12.2.7 peer-isolation 的隔离 Zephyr 树中，依次应用 reassembly/cache-lifecycle.patch、reassembly/cache-test-seam.patch、mac-followup/cca-attempt-trace.patch、mac-followup/cca-backoff-trace.patch、mac-followup/burst-fair-experiment.patch。各补丁按顺序依赖。测试配置开启 C1B_ATTEMPT_TRACE、C1B_CCA_ATTEMPTS 和 C1B_TX_FRAME_TRACE 可记录退避，关闭后不记录。burst 候选另需 CONTENTION_MEMORY、AIRTIME_FAIR、BURST_FAIR。配置及 UART 保存在证据 ZIP。下一步需要在不扩大协议预算的前提下验证新的竞争调度方案，逐一分析失败样本。
