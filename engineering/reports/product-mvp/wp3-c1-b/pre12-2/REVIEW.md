# 独立技术复核

独立 Reviewer 对两个修复包的精确提交进行了只读审查，并独立重跑 HAL 源码条件测试。主机测试使用无线及调度 stub，不能覆盖真实芯片抢占。

## HAL

源码与主机测试 PASS，端到端 PARTIAL。审查提交 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa。Reviewer 检查了 ch7 使用、同步和异步审批、嵌套状态变化、时隙失效及硬件触发 fallback。独立运行 11 场景和 1000 次循环的 ASan/UBSan 检查通过。前提为单核 Cortex-M 与驱动临界区契约。物理时序仍待验证。

## TEMP

源码与外设测试 PASS。Infrastructure 提交 902f64c335b78f3b6369d99ea79cf08047ce1009，Host 提交 02d3260b11c3ee686d1cf71d1e1879f9ca38e9d3。Reviewer 核对寄存器、START/STOP、DATARDY、IRQ、PPI 和一次性测量语义。6/6 单测与系统工作队列对照支持实现。36 µs 为典型测量时间，模拟校准简化及忙时重复 START 的假设仍有限制。

## 联合

PARTIAL。原模型加修复 HAL 和 TEMP 后，两种大包仍出现 ACK_ARM_RETURN=0。观察记录支持当时未满足 ACK 调度窗口，无法唯一判定模型或 HAL 的贡献。S34 同时改变 TIMER/PPI/EGU/RADIO 语义，诊断中两尺寸各有一次成功，不能据此批准其正式合入。两尺寸均未达到正常配置的十次独立成功。真实 RF 和远端 CI 未验证。

Host gitlink 引用本地未发布的 Infrastructure 提交。干净远程 clone 无法保证获取该对象，复现时需提供本地仓库或另行发布授权。
