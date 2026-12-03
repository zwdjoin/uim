# ARCH-001 候选：Device Core 首片架构

状态：局部候选；维护者已批准本文首片架构边界用于 CORE-001 实现，不代表 ARCH-001 全文冻结。整合来源：历史 ARCH-001 v0.1 `c3facffa` 与 v0.2 `1b88e95f`；v0.2 明确承接并收敛 v0.1，不将其余章节静默丢弃。本稿限定 CORE-001/002 所需边界。方向决议记录见 [2026-12-03 维护者决议](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-device-core-maintainer-decision) 与 [CORE-001 批准记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-core-001-batch-authorization)。

## 建议架构边界

- Core 是可独立构建的 C11 库，暴露不依赖 C++ ABI 的 opaque-handle C ABI。
- C ABI 是 C/C++ 及宿主集成边界，不承诺跨处理器/编译器 ABI 二进制兼容；版本、结构尺寸、自然对齐与保留字段须由公共契约固定。
- 每个 Core 实例拥有独立可变状态、内存预算和回调上下文；可共享只读常量表须明确不可变。
- 所有平台时间、硬件与外部能力经 HAL/Provider 注入；Core 不直接依赖 OS、模拟器全局状态或特定芯片 API。
- Registry 维护能力描述及实例生命周期；能力执行由 Provider 承担。设备发现来源不是 HAL 活性的同义词。
- 同一实例按调用方外部串行/单写者；不承诺同实例多线程安全。跨实例可交错推进且状态/预算隔离；真正并行还要求调用方共享的 Allocator、HAL 与上下文满足其自身并发约束，不由 Core 隔离承诺推导。
- CORE-001 允许生命周期阶段同步完成；start/stop 的返回表示请求受理，实际状态由查询确认。首批不引入完整异步运行时、取消或迟到回调机制。
- Core 是产品运行时主体；HAL 提供平台/硬件依赖边界；Provider 封装实际能力实现并依赖 Core/HAL 接缝；Simulator 以 C++17 托管真实 Core 实例并提供 Virtual HAL。首批不实现完整 Provider Registry、Virtual HAL 或 Simulator，且不得令 Core 反向依赖 Simulator/Provider 全局状态。
- Core-001/002 不承诺异步取消及 stale-handle 代次安全；分别留给后续 CORE-006/HAL 和 CORE-003 接口契约。

## 设计约束

创建需先验证输入、再逐阶段取得资源；初始化失败按取得顺序逆序清理，不发布可运行实例。对象池容量显式且受实例预算约束；溢出、容量耗尽和释放配对必须有可观察结果。所有权逐参数标注借用、复制、转移。真实平台和 simulator 使用相同 Core 源与 HAL 边界。

## 仍待维护者批准或后续专项定义

维护者已确定 C11/C ABI/HAL/Provider/Simulator 方向及实例隔离原则。本稿仍须作为确切文件版本提交评审；正式支持的平台/工具链矩阵、HAL/Provider 完整接口、Virtual HAL 运行时和并发共享资源要求属于后续范围。对象池细节由 CORE-002 候选定义，不扩展 CORE-001。

不改变正式架构文件、接口或 schema；不把 S1 试验实现视为架构验收。
