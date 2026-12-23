# UIM 当前状态（2026-12-23 UTC）

## 基线

- 仓库：`zwdjoin/uim`；默认分支：`main`。
- 最新已核验 HEAD：`77eb42fd1f88c0ff5a5151e7be53003155066261`，PR #122 的文档基线同步 merge commit；PR #121 收尾阶段 merge SHA 为 `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`。
- PR #121 reviewed Head `5dde4234c0e866196ee8cdb94512b172ee6f4cb0`，merge SHA `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`。PR #122 reviewed Head `8344d6938858a5e4bb9dae07eedadb445e750c2a`，merge/current main `77eb42fd1f88c0ff5a5151e7be53003155066261`。PR #119 merge `c2839672d5c09f5c20f45e88cd443e9102504862` 仍是 WP3-C.0 实验起点，不是当前 main。
- PR #121 精确 Head 的必需 PR checks 全部 SUCCESS；macOS `SKIPPED`，不计为通过。独立会话 Agent 文档 Review PASS，绑定该精确 Head；这不是 GitHub 正式 Review。
- PR #121 合并 main `2876466…` 与 PR #122 合并 main `77eb42fd1f88c0ff5a5151e7be53003155066261` 的 Studio、Studio UI、Bootstrap structural checks、WP3-B Zephyr Core-only push CI 均 SUCCESS；macOS skipped 项不计通过。见 Evidence Index。
- `HANDOVER.md`、`PROJECT_STATUS.md` 和本目录收尾报告已由 PR #122 同步到当时核验的 main `77eb42fd1f88c0ff5a5151e7be53003155066261`；PR #123 是当前这次同步记录的文档 PR。

## 阶段结论

| 工作 | 交付/集成状态 | 验收状态 | 边界 |
|---|---|---|---|
| WP1 | Core/MCU 只读评审及差距资料已形成 | 条件通过的技术基线；不是产品验收 | 候选 REQ/TC 与正式 M0/M1 不因此改变 |
| WP2-A | Crypto backend PR #110、记录 PR #111 已合并 | 已交付并通过各自记录的实现测试/CI | Host 验证不等于 MCU 硬件验证 |
| WP3-A | Renode Fork PR #1/#2 合并；#3 OPEN；UIM PR #112 OPEN | **PARTIAL** | 默认 MAC ACK NO_ACK；完整 ACK TX/RX/匹配未证明；CCA/CSMA-CA 忙信道闭环未完成 |
| WP3-B | B1–B4 PR #114–#117 合并；文档 PR #118/#119 合并 | Core-only 构建、Host 回归和 Renode 单节点生命周期按报告通过 | 非实体 MCU、非无线/RF、非功耗验证 |
| WP3-C.0 | 两个本地实验提交，未推送、未建 PR | **PARTIAL** | default ACK FAIL；no-ACK/ALOHA 只是诊断对照；C1–C3 未获批 |

## WP3-B 实测摘要

基于已合并的 B4 验收报告：Zephyr v3.7.0、SDK 0.17.4、GCC 12.2.0、Renode v1.17.1；实际 C11 Core ELF 在 Renode 单节点运行。Host MCU-backend CTest 37/37；Renode Robot 3/3 独立运行，每次三代 Runtime 生命周期。Flash 136,832 B（1 MiB 区域）；静态 RAM 31,424 B（256 KiB 区域），低于获批 209,715 B 上限且剩余 230,720 B。该资源值对应当前无网络栈 B4 固件，不代表 WP3-C 网络镜像峰值。

## WP3-C.0 实验摘要

最终实验提交为 `a3494c35707102fbd98d2bb2ee1a8b8f1dface44`，基于 main `c283967…`。Zephyr native 802.15.4/6LoWPAN/IPv6/UDP 使用实际固件和精确 Renode 构建。默认 ACK-required 配置下驱动报告 `NRF_802154_TX_ERROR_NO_ACK`；观察到的小包 UDP echo 不证明 MAC ACK 闭环。无 ACK/ALOHA 诊断对照中 56/512/1080 B 三次重复成功，1080 B CRC32 `82e05eb1`，但它不满足 C0 默认 MAC 验收要求，也不是 UIM Core Frame。受控 CCA BUSY→release→IDLE 未完成；运行峰值 RAM UNKNOWN。C0 精确提交的独立会话 Agent 只读 review 为 PASS（不是 GitHub 正式 Review，也不是产品验收）。因此 C0 仍 PARTIAL，且 C1/C2/C3 未授权。

## 治理和恢复

- `.maef/framework.lock.json` 锁定 MAEF 0.5.2，`host_status=NOT_CONFIGURED`；本环境 `maef` CLI 不可用，正式 Runner/Lease/Fencing 未验证。
- `.maef/progress.json` revision 35 保留；本轮没有原生 MAEF CLI 更新，也不声称 recover 通过。
- 正式 REQ/TC/DAG/Gate/M0/M1 状态没有变更；本次只做文档收尾。
- GitHub 当前开放 PR 包含 #112、#80、#6、#1。#112 是 WP3-A 实验 PR；其余为历史/恢复或 MAEF 相关 PR，均不因本报告自动关闭。
- C0 worktree 有两个仅本地提交：`fea70aab52c637dd19d65df5aaaee51f249451e0`、`a3494c35707102fbd98d2bb2ee1a8b8f1dface44`；未推送、未建 PR。其他旧 worktree 中 `/workspace/uim-maef-v056-recovery` 有 4 处未提交改动，本次未触碰。完整盘点见主报告。

## 下一步

先由维护者决定是否另行授权 WP3-A ACK/CCA 模型调查或修复，以及是否继续 C0（需处理 ACK blocker 后重验）。不启动 C1–C3。与 ACK 无依赖的 Core/Studio 工作可在明确任务和有效授权下另行继续。
