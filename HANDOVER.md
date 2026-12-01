# ChatGPT → Codex 正式交接（候选）

## 2026-11-30 收敛第二轮与分层门禁提案

已核实MAEF PR12进入main，UIM PR7进入仍开放的PR6分支（c1f65da）；本轮建立独立后续分支，不重做旧提取。通用接口补资源预算/根目录拒绝和只读重算测试，薄适配补缺能力BLOCKED与接口回归；批准、strict及正式任务状态不变。精确实现与实际测试见本仓库convergence-002报告；分层CR保持PROPOSED，用户批准前不生效。

## 2026-11-30 工程职责收敛

本轮只提取通用候选证据校验与项目薄适配；产品契约/门禁及批准权留UIM，未更改正式任务或M0/M1状态。MAEF入口docs/research/CONVERGENCE-001.md；UIM入口engineering/reports/convergence-001/README.md。三层开工/验收条件是待批提案，strict继续失败关闭。准确SHA、测试和独评以专属报告为准；不复用旧聊天部署/通过结论。
目标仓库 git@github.com:zwdjoin/uim.git，目标分支 main。此包未推送。

## 2026-11-29 当前交接：MAEF 文件协作与进度试用

上方“当前真实状态”保留其原记录时点，不覆盖为本轮审计事实。本轮从 UIM `main` 基线 `9266ea2805f37d75dccfd68f1e870183aa98f356` 创建独立分支 `integration/maef-native-progress-20261129`。MAEF 最新远端主线实测为 `e08744d7d82b7ac58d60ac36cff3db7cae13dd60`，已包含项目级进度账本 CLI、结构校验和只读 `recover`；版本 `0.1.0`，要求 Python `>=3.11`。

本轮实际变更和命令证据在 `engineering/reports/MAEF_NATIVE_PROGRESS_TRIAL/README.md`、`verification.json` 及同目录原始输出；项目级 MAEF Skill 副本位于 `.agents/skills/maef-native-development/`，7 个文件摘要与该 MAEF 提交一致。`.maef/progress.json` 只记录本次用户明确授权的接入变更，revision 2；`tasks` 与 `tests` 都为空，未把 `UIM-ENG-BOOT-005` 伪装成获批任务。恢复结果正确报告无活动任务/测试、`ready_to_resume=false`、阻塞和下一步。MAEF 账本不替代 UIM 正式任务状态、审批、租约或验收。

首个集成提交：`095a3d5e41ac9c50fafc814bdd950bf4676ddf75`。该提交后的独立 `recover` 已在报告中留证，退出码 1 来自账本明确的未解决阻塞，Git 工作区为空且账本摘要前后相同。

账本 revision 2 及其关联首个集成提交的元数据提交：`97a831a237065c31940e12684c38e8821ccd29ae`。它只更新 `.maef/progress.json`，不包含任务状态或测试结果。

Codex CLI 0.166.0 已发现 Skill 接口元数据，但模型请求连续超时，宿主是否实际加载/遵循仍 **NOT_VERIFIED**。系统默认 Python 3.9.6 不满足 MAEF `>=3.11`；本次 CLI 只安装在 `/private/tmp` 隔离环境，未配置 UIM 可移植运行时。项目 sidecar 部署只检查 plan，因 MAEF 缺少通用项目引用复核更新机制而未 apply；未创建 `.maef/framework.lock.json`、未改 UIM 正式 `engineering/framework.lock.yaml`。`engineering/maef_adapter.yaml` 仍 `unverified`。

没有获批可执行的既有 UIM 任务：现有 M0 任务仍为候选/阻塞状态。没有执行业务任务，也没有修改 M0/M1 状态、SPEC、业务代码或验收结论。下一步由维护者指定/批准一项现有 M0 任务及有效路径；之后才按原任务ID记录需求、依赖、路径、真实测试、证据和实现提交。project-sidecar 还须等待受控引用更新机制。接手后先核对 Git，再读取本节、试用报告和 `.maef/progress.json`，运行只读 `maef progress check` / `recover`；不得因本地账本恢复而认领任务。

## 当前真实状态
原Bootstrap已存在；本包保留原工程任务、候选契约、测试向量及CI。没有新增UIM业务实现。完整原文0/15，正式冻结0/15；产品测试、MAEF及Codex本机能力尚未验证。历史原文片段独立保存，不能作为完整规范。

## M0执行顺序
1. 检查 FILE_MANIFEST.sha256 和本次迁移报告；阅读原文索引及阻塞清单。
2. 从原始对话导出或人工复制15份完整规范（包括版本和全部章节），保存独立历史版本，记录来源。使用 tools/bootstrap/stage_original.py 暂存并计算摘要；维护者核对完整性后通过正式变更审批导入规范路径，更新 source_manifest.yaml（FULL_ORIGINAL、批准、摘要），绝不自动批准。
3. 对照原文逐条核对需求、AC、INV、TC、任务及契约，补齐 source_traceability.csv 的条款定位和独立可执行测试。关闭冲突清单；任何缺失均阻塞对应冻结。
4. 实际验证 MAEF/Codex 版本及执行权限、租约、Worktree、恢复、证据接口。缺失通用功能回到MAEF，不在UIM重建。
5. 编译候选ABI、完善Schema、参考协议、状态机及黄金向量。维护者审批冻结，再启用正式任务调度。
6. M1–M5逐阶段验收；不得跳过M0或将参考向量通过视为产品通过。

## 接管提示词
读取 CONTEXT.md、HANDOVER.md、AGENTS.md、START_CODEX.md、engineering/CONTEXT_OPEN_ISSUES.md 和真实Git状态。从最早可安全执行的M0任务开始，保留缺失标记；仅依实际代码及证据判定完成，不补造原文，不扩大业务，不绕过门禁。每阶段保存检查点，普通任务完成后由已验证的协调器继续调度。
