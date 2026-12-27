# Renode 与 nRF52840 Timer 语义对照

源码层已确认 nRF52840 TIMER 模型与硬件/HAL 假设不一致；但尚未确认该差异单独导致 ACK 失败。RADIO 模型没有改写。锁定 Renode Host / Infrastructure 未更改的基线源码在试验结束时已恢复原 SHA，临时 Timer patch 仅保存在证据目录。

| 项目 | nRF52840 规范 / HAL 假设 | 锁定 Renode 模型 | 观察 |
|---|---|---|---|
| TIMER 计数结构 | 一个计数器与多个 CC 比较值 | 每个 CC 由一个 ComparingTimer 管理 | 不等价语义风险 |
| START/STOP/CLEAR | TIMER task 作用于共享计数器；STOP 保留，CLEAR 清零 | task 回调遍历内部计时器 | 基础功能有建模 |
| SHORTS | 偏移 `0x200`，compare event 可触发 shortcut task | `DefineRegisters()` 未定义 SHORTS | 读回 0，HAL shortcut 效果缺失 |
| SHUTDOWN | TASKS_SHUTDOWN 偏移 `0x010` | 未定义该寄存器 | HAL 依赖无法按硬件完成 |
| PPI/EGU | DISABLED 事件可硬件连接 task | PPI 收到事件后调度 endpoint callback | 事件连通存在，但与计时语义组合需谨慎 |
| RADIO ACK | RADIO 规范定义 TX/RX 状态及事件 | 本轮没有改 RADIO 模型行为 | 未证明 RADIO 模型 ACK 语义相同，也未认定其是此次根因 |

源码对照：Renode `NRF52840_Timer.cs` 只定义部分 task/CC 寄存器；`NRF52840_PPI.EventReceived()` 使用 `ExecuteInNearestSyncedState`；Nordic HAL `rxframe_finish()` 依赖 TIMER 重启，ACK arm 使用 CC1 ramp 时刻和 SHORTS/CC 清理。临时模型 stand-in 加 copied-HAL START/延迟组合干预后恢复了可观察 ACK 生命周期。Timer stand-in/无额外 START 仍失败；baseline Timer + START-only 也已单独实测并失败。因此结果只支持多条件交互与故障有关，不能把 Timer mismatch 单独认定为充分根因；下一步需能将 Timer 语义、HAL START 与延迟作为独立因素做 2×2 判别。


## 因素矩阵

| Timer peripheral | Copied HAL START | Copied HAL delay | 结果 |
|---|---:|---:|---|
| baseline | no | no | arm false |
| baseline | no | yes | arm false |
| baseline | yes | no | arm false |
| baseline | yes | yes | arm false |
| baseline | yes | no | arm false |
| Timer stand-in | no | no | arm false |
| Timer stand-in | no | yes | arm false |
| Timer stand-in | yes | no | arm false |
| Timer stand-in | yes | yes | ACK lifecycle observed twice |

2×2×2 矩阵已覆盖 Timer 模型、START、delay 的八个组合。baseline Timer 四种组合均失败；Timer stand-in 下 START-only、delay-only 均失败，START+delay 两次正向。固定 START+delay 时 baseline 与 stand-in 结果不同，说明 Timer 模型语义参与该组合；在该临时仿真试验中因素间存在交互。由于 stand-in 未实现完整共享 counter 语义，不能据此宣称符合硬件的修复或真实产品根因。

规范参考：[Nordic nRF52840 TIMER peripheral](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/timer.html)。其中单一 timer counter、多 CC compare、task 寄存器和 SHORTS offsets 为本次对照依据。寄存器/行为判断限定 nRF52840，不外推其他芯片。

实验后临时 Timer 文件改动已反向应用；Timer.cs SHA 为 `e901e097dc640cb2f746b43226af9e09373c56ec43d5ce6bcbc28eb3e51c41f8`，Infrastructure.dll SHA 为 `193994a2402e25fe7dd744b9a97fce261fa5d0e7c15fea805a897decb5161f42`。Renode Host checkout HEAD 为 `cfd6808b2a242d72e7adde457aaf6332ce9190ef`，其记录的 Infrastructure gitlink 为 `43995ff3c32267466c893e41aabc492bfed0600b`；实验 checkout 实际子模块 HEAD 是 `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`，所以 Host `git status` 显示 `M src/Infrastructure`。子模块内工作树 clean。报告将该 checkout 标为 gitlink 不一致，未称其为 clean host checkout；没有通过切换/覆盖外部工具树消除差异。

真实硬件结论：未验证。Renode ACK 成功实验没有资格证明真实 RF、硬件 ACK、时序裕量、FRAGN 或产品验收通过。要验证真实设备，需要两台 nRF52840、实际批准版本固件、射频链路及可抓取的逐事件诊断。当前缺设备，故硬件根因仍 UNKNOWN。
