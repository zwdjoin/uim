# Renode 与 nRF52840 Timer 语义对照

本次被确认的不一致位于 nRF52840 TIMER 模型，而不是被改写的 RADIO 模型。锁定 Renode Host / Infrastructure 未更改的基线源码在试验结束时已恢复原 SHA，临时 Timer patch 仅保存在证据目录。

| 项目 | nRF52840 规范 / HAL 假设 | 锁定 Renode 模型 | 观察 |
|---|---|---|---|
| TIMER 计数结构 | 一个计数器与多个 CC 比较值 | 每个 CC 由一个 ComparingTimer 管理 | 不等价语义风险 |
| START/STOP/CLEAR | TIMER task 作用于共享计数器；STOP 保留，CLEAR 清零 | task 回调遍历内部计时器 | 基础功能有建模 |
| SHORTS | 偏移 `0x200`，compare event 可触发 shortcut task | `DefineRegisters()` 未定义 SHORTS | 读回 0，HAL shortcut 效果缺失 |
| SHUTDOWN | TASKS_SHUTDOWN 偏移 `0x010` | 未定义该寄存器 | HAL 依赖无法按硬件完成 |
| PPI/EGU | DISABLED 事件可硬件连接 task | PPI 收到事件后调度 endpoint callback | 事件连通存在，但与计时语义组合需谨慎 |
| RADIO ACK | RADIO 规范定义 TX/RX 状态及事件 | 本轮没有改 RADIO 模型行为 | 未证明 RADIO 模型 ACK 语义相同，也未认定其是此次根因 |

源码对照：Renode `NRF52840_Timer.cs` 只定义部分 task/CC 寄存器；`NRF52840_PPI.EventReceived()` 使用 `ExecuteInNearestSyncedState`；Nordic HAL `rxframe_finish()` 依赖 TIMER 重启，ACK arm 使用 CC1 ramp 时刻和 SHORTS/CC 清理。临时模型 stand-in 加 copied-HAL 条件干预后恢复了可观察 ACK 生命周期，基线失败可重复，支持该层因果关系。

规范参考：[Nordic nRF52840 TIMER peripheral](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/timer.html)。其中单一 timer counter、多 CC compare、task 寄存器和 SHORTS offsets 为本次对照依据。寄存器/行为判断限定 nRF52840，不外推其他芯片。

真实硬件结论：未验证。Renode ACK 成功实验没有资格证明真实 RF、硬件 ACK、时序裕量、FRAGN 或产品验收通过。要验证真实设备，需要两台 nRF52840、实际批准版本固件、射频链路及可抓取的逐事件诊断。当前缺设备，故硬件根因仍 UNKNOWN。
