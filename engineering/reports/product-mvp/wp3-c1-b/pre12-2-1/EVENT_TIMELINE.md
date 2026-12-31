# 事件时间线

原始记录见 evidence/trace-ring-v2-456.csv.gz。该版本的 kind 400 使用 a=帧长、b=RADIO 状态、c=缓冲哈希。序号 994/995 在 4.220 ms 记录状态 11，序号 1102/1119 在 6.070 ms 以相同哈希记录状态 2。结合原始模型接收路径，可见发送期间接收的帧被延迟处理。此处仅证明队列行为，尚不能单独解释完整故障。

候选示例 evidence/K-filtered-456-1.csv.gz 的序号 3586 为 TX 帧，长度字段 120、FCF 0x9861、DSN 8。随后同一接收侧的 RADIO 事件、DISABLED → PPI → EGU15 → TIMER 链以及 DSN 8 的 5 字节 ACK 发送可在原始记录中核对。序号 3698 是 ACK TX，3700 是 medium 投递记录。该帧成功不代表整个候选稳定。

候选 CSV 的 ticks 单位为 100 ns。local_ticks 与 clock_ticks 属于机器时钟观测，跨节点数值不能直接当作同一个硬件时钟；sequence 为记录顺序。kind 100/101/102 表示 TIMER 写/读/比较，200/201/202 表示 PPI 写/事件回调尝试/实际派发，300/301 表示 EGU 写/触发，400/401/402/404 表示 RADIO 接收/事件/任务/发送，500/501 表示 medium 发送/投递。字段定义见 tools/instrument-final.py 与 patches/verified/final-window-observation.patch。

PPI 201 包含尚未匹配的回调，不能全部计作实际触发。应以 202 及对应端点核对。哈希仅用于辅助关联，不能单独证明唯一身份。trace 含插桩，开销和跨节点顺序均可能改变结果。
