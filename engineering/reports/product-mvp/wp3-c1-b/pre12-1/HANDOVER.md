# PRE12.1 交接

调查工作树分支 `investigation/pre12-1-continuous-ack-root-cause`，从 PRE12 本地 HEAD `9982e84f4a65dad27c75853fcc003c4144140c25` 派生。新增的唯一代码均在 `tests/platforms/zephyr/c1b_diagnostics/wireless/`：将固定容量 ACK probe 加入测试固件并在运行结束后输出记录。无 UIM 产品通信、Core API/ABI、Wire Format、Zephyr 上游源码、正式 Nordic HAL checkout 或 Renode RADIO 模型修改。

PRE12.1 在 Renode 中确认 Timer 模型语义缺口会使 Nordic HAL ACK arm 状态链失效；报告中的正向干预是临时 Timer stand-in + copied HAL，非基线/修复。硬件根因 UNKNOWN、外部阻塞；PRE10 仍 BLOCKED。未跑正式无线验收，未修改正式 REQ/TC/DAG/Gate/M0/M1，未推送/合并。

首要下一步：取得两块 nRF52840 及射频测试授权，使用与 PRE11/PRE12 锁定的固件追踪真实 Timer/RADIO/ACK 生命周期。若真实硬件复现后确认独立 HAL 根因，另行申请实现范围。若先处理仿真器，单独授权 Renode Timer peripheral 修复和测试。之后由独立 Reviewer 对最终精确 commit 复核。

详见 `ROOT_CAUSE_REPORT.md`、`STATE_MACHINE_ANALYSIS.md`、`EXPERIMENT_RESULTS.md`、`EVIDENCE_INDEX.md`。哈希分别见 `SHA256SUMS` 和 `BUILD_ARTIFACTS.sha256`。
