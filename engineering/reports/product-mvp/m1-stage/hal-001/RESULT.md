# HAL-001 Simulation Clock/Timer Adapter

为仿真 Host 增加固定容量、单调虚拟时钟与 wake deadline 适配器。接口仅借用 `VirtualClock` 和 `EventScheduler`，不改公共 ABI、不调用 Core Poll、不访问真实 timer 或休眠。

实现包含每 Host 单 wake slot、32/32 slot-generation event key、generation 防回绕及 ABA 防护。首次 arm/re-arm 使用 Scheduler `schedule`；armed 更新使用原子 `reschedule`；消费只接受匹配 generation。过去期限、容量、sequence/delta/generation 耗尽保持旧状态。stale Scheduler token 进入 Faulted、保留诊断，并须显式 disarm 后恢复。

精确产品提交：`19437fa7affe9d57a5812a187569ec8e6ccca81a`。独立技术评审 PASS。Debug、ASan/LSan、UBSan 全仓 CTest 均 16/16；strict C11/C++17 警告视为错误。完整命令输出及 SHA256 位于 `evidence/`。

这是候选产品实现，不代表正式需求验收。GATE-M0、正式 DAG、任务状态及 M0/M1 验收结论未改变。
