# UIM 项目阶段性全面收尾报告

最终冻结核验时间：2026-12-23 UTC。权威基线为 PR #121 合并后的 GitHub `main`。WP3-C.0 的实验基线仍是其启动时的历史 main `c2839672d5c09f5c20f45e88cd443e9102504862`。

## 结论摘要

阶段收尾 PR #121 普通 merge commit 为 `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`；其后只含恢复资料同步的 PR #122 普通合并，最新 main 为 `77eb42fd1f88c0ff5a5151e7be53003155066261`。#121/#122 的精确 Head 必需 CI 和各自合并后的 main 四个 push workflow 均 SUCCESS；独立文档 Review 均 PASS，macOS skipped 项不计为通过。

- **WP1**：形成 Core/MCU 只读评估基线；有条件技术评审结论不是产品验收。
- **WP2-A**：Crypto backend 实施与文档已通过 #110/#111 合入 main，保留 Host/MCU 验证边界。
- **WP3-A**：PARTIAL。模型修复和局部验证存在，但默认 MAC ACK 仍 NO_ACK，ACK 闭环没有通过证据；CCA/CSMA-CA 忙信道验收不完整。UIM #112 仍 OPEN。
- **WP3-B**：B1–B4 产品切片均经 #114–#117 合入；#118/#119 收尾文档已合入。B4 的 C11 Core 在 Renode 单节点生命周期验证通过，但不代表真实硬件、无线或功耗验收。授权产品 PR 预算 4/4 已用完。
- **WP3-C.0**：PARTIAL，实验分支最终提交 `a3494c3…` 尚未推送/合并。默认 MAC ACK 失败；no-ACK/ALOHA 下三次 56/512/1080 B UDP echo 是诊断结果，不满足 C0 默认验收。CCA 三轮受控验证未完成，运行峰值 RAM UNKNOWN。C0 精确 SHA 独立只读 Review PASS，但这不改变产品验收。C1–C3 未授权、未启动。

没有证据表明这些未解决无线问题阻塞所有 Core 或 Studio 工作；它们阻塞 WP3-A PASS、WP3-C.0 PASS 和依赖可靠默认 MAC 的后续 WP3-C 网络阶段。

## Git/PR/Issue 基线

完整 UIM PR #102–#112、#114–#119 状态和 SHA、Renode Fork PR #1–#3、Issue 状态见 `UIM_DELIVERY_MATRIX.md`。关键项目：

- PR #119 merged `c283967…`；#118 merged `ed479275…`。
- #114/#115/#116/#117 merge SHA 依次为 `58aa0c56…`、`6e0890e2…`、`705df837…`、`2bf7e493…`。
- #112 OPEN，head `e3b022213e959b30ee03d5efd01e87e4f8754f34`，reviewDecision 为空；本次不修改该 PR。
- Renode Fork #1/#2 merged，#3 OPEN；Fork PR 通过不等于 WP3-A 产品验收。
- Issues #95 CLOSED；#101/#106/#113/#120 OPEN。#113 的 B1–B4 产品预算已 4/4 使用；#120 只批准 C0，7 天期限从 2026-12-23 14:35:05Z 起算，未授予 C1–C3。
- 最终 main 的具体 workflow run ID、PR checks 和报告入口见 `UIM_EVIDENCE_INDEX.md`。

## WP3-A：无线模型及 MAC 验收

WP3-A 当前整体保留 PARTIAL。C0 报告和 WP3-A 历史证据共同表明：default ACK-required 下有 NO_ACK；请求帧到达、UDP 应用层 echo、显式 ACK PSDU 或模型事件片段均不能替代真实自动 ACK 生成、发送、接收、匹配和 Zephyr TX completion 闭环。当前没有完整独立事件时间线证明闭环。

CCA 证据需区分空闲/忙碌检测、模型介质活动、驱动路径、CSMA-CA backoff/retry 和真实 RF 能量。现有证据未完成受控三轮 BUSY→release→IDLE 实验，不能把部分日志升级成通过。

## WP3-B：Core-only MCU 软件路径

PR #114–#117 依序交付 Zephyr Core-only target、静态有界内存、Zephyr Runtime/Clock/Poll/Wake、Renode 单节点生命周期。PR #118/#119 补齐收尾记录。B4 报告记录 Host CTest 37/37、三次独立 Renode Robot 运行（每次三代 Runtime lifecycle），静态 RAM 31,424 B、Flash 136,832 B。资源门槛适用于该 B4 固件 profile。结果是软件仿真，不代表实体 nRF52840 板、RF 或功耗。

## WP3-C.0：本地实验与独立 Review

C0 的最终实验工作树为 `/workspace/uim-wp3-c0`，分支 `experiment/wp3-c0-6lowpan-udp`，HEAD `a3494c35707102fbd98d2bb2ee1a8b8f1dface44`；该分支从 C0 起始 main `c2839672d5c09f5c20f45e88cd443e9102504862` 增加两个本地实验提交，未推送、未创建 PR。该隔离工作树报告实际 Zephyr 3.7.0 firmware、Renode 1.17.1 精确加载构建。default ACK-required 观察到 `NRF_802154_TX_ERROR_NO_ACK`，因此 C0 PARTIAL。ACK-disabled/CSMA-disabled ALOHA diagnostic 56/512/1080 B 三轮双向 echo 及 1080 CRC32 `82e05eb1` 只是诊断；不能作为默认 C0 通过或 UIM Core Frame 验收。

独立会话 Agent 对精确 C0 SHA 执行只读 review，PASS（范围仅为脚本、Robot、证据真实性/报告、授权边界复核）；这不是 GitHub 正式 Review，也没有 GitHub review comment/approval artifact。审阅者确认没有阻断项，并指出 Robot 断言直接覆盖 1080 B，56/512 B 三轮结果由归档运行日志支撑。review PASS 不改变 C0 PARTIAL。CCA 受控三轮与峰值 RAM 仍未完成/UNKNOWN。

## 未解决问题和阻塞边界

P0：当前未证实普遍性已交付功能故障；不虚构 P0。

P1：MAC ACK 闭环、受控 CCA/CSMA-CA 忙信道验证、C0 默认 ACK 验收。它们阻塞无线工作包的相应 PASS，但不自动阻止无关 Core/Studio 工作。

P2：C0 网络镜像运行峰值 RAM UNKNOWN；C0 当前只在本地实验分支，main 无该报告；#112 无正式 GitHub review 证据。

P3：MAEF Runner/Lease/Fencing 未验证、CLI 不可用；历史 PR #80/#6/#1 尚 OPEN。以上不是产品验收结论。

详细问题卡与建议见 `UIM_OPEN_ISSUES.md`。

## 工作区与数据保护

本次使用独立文档 worktree。C0 worktree 的两个本地提交及实验数据均未改动。`/workspace/uim-maef-v056-recovery` 有 4 处未提交修改，已保护且未读取/改写内容。没有修改产品代码、WP3-B Runtime、Zephyr driver、Renode RADIO、正式 REQ/TC/DAG/Gate/M0/M1，亦未修改 #112。

## 后续建议

1. 维护者先决定是否为 MAC ACK 根因分析/修复开立范围明确的 WP3-A 工作；不可通过关闭 ACK 或伪造事件绕过验收。
2. 视 ACK 根因与 C0 期限，维护者决定是否重新授权/续做 C0 并完成 CCA、峰值 RAM 及完整默认路径复验。
3. 在 C0 PASS 且取得独立授权前不启动 C1/C2/C3。
4. 与无线问题无依赖的 Core/Studio 工作，仅在明确需求、授权和正常质量门禁下继续。
5. 按需核实 MAEF CLI/Runner，而不伪称 Progress revision 35 已恢复。

项目收尾 PR #121 已合并（`2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`）；PR #122 随后完成只读恢复记录基线同步（`77eb42fd1f88c0ff5a5151e7be53003155066261`）。两者各自精确 Head Review、CI 及合并后 main CI 均已核验。正式 REQ/TC/DAG/Gate 与 M0/M1 状态保持不变。本次冻结不批准下一阶段产品开发。

## 本地 worktree 核查

在收尾 worktree 建立后再次读取 `git worktree list` 和各 worktree Git 状态：

- `/workspace/uim-project-closeout`：本次文档 worktree，基于核验时的当前 main；该检查点的工作树干净。随后 PR #121/#122 均为文档记录变更，精确 SHA 以 GitHub PR 记录为准。
- `/workspace/uim-wp3-c0`：`experiment/wp3-c0-6lowpan-udp`，HEAD `a3494c35707102fbd98d2bb2ee1a8b8f1dface44`，干净；相对 C0 起始 main `c2839672d5c09f5c20f45e88cd443e9102504862` 有两个本地实验提交，未推送。
- `/workspace/uim-maef-v056-recovery`：HEAD `cc386a97b27067722089333313cc501df4e27835`，4 个未提交改动，behind 73；未触碰。
- `/workspace/uim`：`work`，干净，HEAD `44434322457fb5480649d7491011436165e54445`，是当前 main 的祖先。
- 其余 Studio、WP2、WP3-A 和历史 worktree 在本次检查时均干净；多个分支停留在已合并的旧 Head 或落后 main。未清理、重置或删除任何 worktree。

## 本次文档变更与检查

写集限于 `HANDOVER.md`、`PROJECT_STATUS.md` 和 `engineering/reports/project-closeout/` 下五份收尾文档。没有把本地 C0 实验文件并入该文档 PR。最终收尾文档 PR #121 已普通合并，merge SHA `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`；精确 Head 与合并后主线 CI 均通过（macOS skipped 不计通过）。
