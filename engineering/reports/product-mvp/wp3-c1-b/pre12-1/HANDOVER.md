# PRE12.1 交接

调查工作树分支 `investigation/pre12-1-continuous-ack-root-cause`，从 PRE12 本地 HEAD `9982e84f4a65dad27c75853fcc003c4144140c25` 派生。新增的唯一代码均在 `tests/platforms/zephyr/c1b_diagnostics/wireless/`：将固定容量 ACK probe 加入测试固件并在运行结束后输出记录。无 UIM 产品通信、Core API/ABI、Wire Format、Zephyr 上游源码、正式 Nordic HAL checkout 或 Renode RADIO 模型修改。

PRE12.1 的整体状态为 ROOT_CAUSE_PARTIALLY_CONFIRMED：基线 ACK arm false 可重复；Renode Timer 缺 SHORTS/TASKS_SHUTDOWN 且 CC 计时建模与硬件共享 counter 不同，但 Timer-only 干预仍失败。只有 Timer stand-in + copied HAL START/延迟的组合实验恢复 ACK 生命周期，因果充分性未隔离。真实 nRF52840 根因 UNKNOWN、外部阻塞；PRE10 仍 BLOCKED。未跑正式无线验收，未修改正式 REQ/TC/DAG/M0/M1，未推送/合并。

首要软件下一步：执行 2×2 Renode 判别实验，分离 Timer stand-in 与额外 HAL START；若仍无法证明充分因果，结论保持部分确认。真实设备下一步：取得两块 nRF52840 及射频测试授权，追踪实际 Timer/RADIO/ACK 生命周期。若真实硬件复现后确认独立 HAL 根因，另行申请实现范围。若处理仿真器，单独授权 Renode Timer peripheral 修复和测试。

详见 `ROOT_CAUSE_REPORT.md`、`STATE_MACHINE_ANALYSIS.md`、`EXPERIMENT_RESULTS.md`、`EVIDENCE_INDEX.md`。哈希分别见 `SHA256SUMS` 和 `BUILD_ARTIFACTS.sha256`。
