# PRE12.1 根因报告

## 结论

**整体状态：ROOT_CAUSE_PARTIALLY_CONFIRMED。** 已确认 Nordic HAL 在 Renode 基线命中 ACK-arm false 的状态检查，也确认 Timer 模型与 HAL/芯片预期存在语义差异；但现有干预把 Timer stand-in、copied HAL 的额外 START 和延迟组合在一起，Timer-only 实验仍失败，不能把 Renode Timer 单独确认为充分根因。真实 nRF52840 与正式无线产品根因仍 UNKNOWN；当前状态 `BLOCKED_EXTERNAL_DEPENDENCY`。本轮没有产品修复，也没有改变 PRE10 状态。

在基线 Renode 中，HAL `nrf_802154_trx_transmit_ack()` 的下游状态检查命中 false：目标 ramp-up 时刻到达后，RADIO 既不处于 TXRU 也未 TXREADY，记录显示 RADIO DISABLED、TXREADY=0；HAL 随即清除 ACK PPI/FEM 并停止相关 timer。调用延迟 192 us，大于 HAL 的 40+23 us 早退阈值，因此不是过短 delay 分支。最终 exact-baseline 两次配置中 Trace OFF/ON 均复现，基础重复各 3 次也一致。

继续向上追踪发现，`rxframe_finish()` 依赖 DISABLED 事件经 PPI/EGU 路径重启 TIMER；HAL 后续使用 TIMER CC1 排 ramp-up，并用 SHORTS/CC0 控制清理。Renode `NRF52840_Timer` 在对应版本只建模 START、STOP、COUNT、CLEAR、CAPTURE、CC 事件等寄存器，未实现 `TASKS_SHUTDOWN` 与 `SHORTS`（虽有寄存器枚举）。运行时观察 SHORTS=0，计数越过 ACK 目标。更深一层，Renode 为每个 CC 使用独立 ComparingTimer；对照 nRF52840 规范，硬件 TIMER 是共享一个计数器和多个 CC 比较寄存器。模型比较计时器在 compare 后的重置/重复事件与共享计数器及 SHORTS 语义不能等价，造成 ACK 窗口调度状态偏离 HAL 假设。

Timer stand-in 且不加额外 START 的实验仍失败；copied HAL 中仅 STOP+CLEAR 会降低计数但仍失败。新补充的 baseline Timer + copied HAL START（有、无 128-cycle delay）两组也都为 false。只有在 Renode TIMER stand-in 与 HAL 副本额外 START/延迟的组合诊断干预下，两个独立运行均观察到双方 ACK arm true、ACK TX start/completion、对端 ACK RX complete。在相同 START+delay 因素下，baseline Timer false、Timer stand-in true；Timer stand-in+START without delay 与 Timer stand-in+delay/no-START 也均 false。结果支持 Timer model/HAL 调度与延迟因子之间的 Renode 交互，但不能确认 Timer 模型单独充分，也不能证明真实硬件根因或产品修复。

## FRAG 与载荷差异

Zephyr 6LoWPAN 分片发送同步等待首片发送结果。PRE11 日志中 FRAG1 返回 NO_ACK；Zephyr 将该发送失败向上返回，因此循环提前结束，下一轮 `ieee802154_6lo_fragment()` 未执行，故没有 FRAGN 构造/发送。这解释了大包在首片失败时的表现。56 B 不需要分片，应用层 Core/UDP 双向响应可完成，但该成功不代表 MAC ACK 成功。ACK 成功情况下自然进入后续 FRAGN 构造仍需独立验证；FRAGN 生成/接收是否另有缺陷尚未证明。

## 插桩边界与竞争假设

同源码、Zephyr v3.7.0、HAL、配置、工具链和 Renode 下，Trace OFF 与 ON 都稳定复现 ACK-arm false；因此“Trace 才造成故障”被排除为本组 Renode 结果的必要条件。ON 增加约 4.2 KB Flash、30,016 B 静态 RAM，故不能据此声称其没有时序或布局影响。基线原始复现和 ON/OFF 一致性只说明观测到的失败不依赖 Trace 开关。

竞争解释：① ack delay 太短——由 192 us 对比 63 us 阈值排除；②仅缺少 START——已完成 baseline Timer + START-only 与 Timer stand-in + START/no-delay 对照，两者都失败；单独 START 不足以恢复；③单纯计数器未清零——STOP+CLEAR 干预仍失败；④ Renode Timer/共享 CC 与 SHORTS 语义不匹配——源码与寄存器观测确认不一致，组合干预与故障有关，但 Timer-only 不成功，因果充分性未确认；⑤ RADIO 交互、模型语义组合或真实硬件同类问题——仍未排除。

## 根因边界

- Renode Timer 源码与 nRF52840/HAL 预期存在已确认的语义差异；该差异与 ACK-arm 状态失败关联，但作为充分根因尚未被单变量实验确认。Renode 因果状态：`ROOT_CAUSE_PARTIALLY_CONFIRMED`。
- UIM 真实 nRF52840 无线 ACK 最终原因：`UNKNOWN / BLOCKED_EXTERNAL_DEPENDENCY`。
- PRE10 保持 BLOCKED；没有开始无线根因修复。

恢复后第一项外部实验：取得两块已知固件版本的 nRF52840 和授权射频环境，在不改变正式 HAL 行为的条件下捕获 Timer/RADIO 事件和 ACK TX/RX，并与本报告中的基线及模型判别序列对照。必须先能复现真实板上 ACK-arm false，才能确认或否定硬件侧同一原因。
