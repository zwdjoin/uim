# 竞争与退避

实验使用软件 CSMA-CA，MAX_BO=4、MIN_BE=3、MAX_BE=5，ACK 和 CCA 开启，ALOHA 关闭，TX_RETRIES=3。每次 L2 重试重新进入现有信道访问。软件 CSMA 在信道持续忙时最多执行 MAX_BO+1 次 CCA 并返回 -EBUSY。L2 不把该错误当作 NO_ACK 重试。

A/B 在各自 runtime 启动时发起发送，没有强制串行。cca-1、cca-2 观察日志分别记录了 stage=5 result=-16 和 TX error=5。后者是 Nordic NO_ACK。前者发生在 TX 前，不能与某个 DSN 直接一一对应。部分样本仅观察到 NO_ACK，不能据此认定全体失败原因相同。

模型 trace 的 CCA busy/idle、CRC 和 ACK 候选计数见 trace-counts.json。该数据不足以证明精确退避次数、每次 ACK timeout 或真实 RF 公平性。未增加重试配置、未关闭 CCA，未修改模型以制造成功。
