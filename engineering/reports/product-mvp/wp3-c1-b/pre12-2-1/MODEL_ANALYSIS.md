# 模型分析

- TIMER 候选使用共享计数与比较调度，并在 MMIO 时同步。需继续验证位宽、预分频、回绕、运行中改写和同周期任务优先级。
- PPI 候选引入外设时钟边界传播、通道组和 FORK 调度。事件与任务之间的延迟不能只用宿主线程调用顺序代替。当前测试未穷尽同周期竞争。
- EGU 候选同步 MMIO 并先锁存事件再通知。触发链测试检查 RADIO DISABLED → PPI → EGU15 → PPI → TIMER START。
- RADIO 候选显式处理收发窗口和状态转换。原始接收队列可保留发送期间到达的帧。候选的 CRCOK 处理和部分 RX END 时序假设仍缺硬件证据。
- 虚拟时钟候选在推进边界派发回调。advanceGate 在外部回调期间仍被持有，存在与总线锁逆序的风险；该风险经源码评审提出，尚无实际死锁的确证。

规范入口为 Nordic nRF52840 Product Specification 的 [TIMER](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/timer.html)、[PPI](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/ppi.html)、[EGU](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/egu.html)、[RADIO](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/radio.html)。这些规范支持寄存器、事件和状态检查的方向，尚不足以证明候选全部延时与硬件一致。尤其不能把 HAL 所需时序直接当成硬件规范。

本轮只在隔离模型中实验；不将模拟器行为推断为实际 nRF52840 RF 行为。
