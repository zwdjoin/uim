# MAC ACK 诊断

测试 hook 在不改变 HAL 调用参数和返回值的前提下记录：TX request、HAL arm call/return（公开 HAL API 为 void 时只表示调用与返回，不冒充 accepted）、TX started/completed、TX timeout/error、ACK requested/generated/submitted/arm return、ACK TX start/completion、ACK RX/DSN match/mismatch、CCA、CSMA backoff/retry、RADIO STATE/事件/IRQ 上下文。事件写入静态预分配 ring，原函数继续执行。

本轮 Renode 观测：56/512/1080 B 发送节点均出现 TX start、frame completion callback 后 TX timeout/失败；接收节点能生成并提交匹配 DSN 的 ACK，但 HAL arm 返回 false，之后没有 ACK TX start/completion。未观察到发送节点匹配 ACK RX。故已证实失败路径的阶段边界，可区分“生成/提交/arm 拒绝”，尚未验证成功 ACK 路径。3-byte ACK 的 DSN 关联还受单次 run 内唯一性约束。

原始记录：`evidence/pre11-{56,512,1080}-{A,B}-final3.uart.log`。模拟器结果不能作为真实无线验收。
