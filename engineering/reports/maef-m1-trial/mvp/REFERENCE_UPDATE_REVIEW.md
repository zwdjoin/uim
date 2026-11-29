# MAEF 外部引用变化复核流程与 UIM MVP 接入候选

状态：`PROPOSED_NOT_APPROVED`。本文件和任务草案仅为评审资料，不登记正式任务，不变更 UIM 任务状态、冻结基线、验收门禁或现有宿主配置。

## 1. 项目自有引用正常更新后的流程

当前 project-sidecar 将外部项目路径保存为 `owner=project`、存在状态和 SHA-256。引用变化后，`deployment-audit` 应显示 `PROJECT_OWNED_CHANGED`；plan/apply 停止。当前 CLI 没有可批准普通外部引用新摘要的复核命令。

因此当前可执行规则是：

1. 项目维护者提交普通文件更新；不碰 `.maef/framework.lock.json`。
2. 运行 `maef project deployment-audit --path PROJECT`，保存旧摘要、新摘要和差异；状态为 `ATTENTION` 时停止，不运行 apply/upgrade/recover resume。
3. 在项目自己的 `engineering/reports/maef-m1-trial/reviews/` 保存复核草案，列出路径、锁中旧 SHA-256、当前新 SHA-256、diff、变更理由、维护者和独立复核者。核对路径确属项目所有且不属于 MAEF 管理写集。
4. 由项目维护者与指定评审者明确批准该路径和新摘要。批准文件本身不更新锁；不得把自述 reviewer 字段当成身份认证。
5. 当前 MAEF 没有普通引用的重新绑定能力。复核后仍保持阻断，直到有独立批准并验收的显式 `reference-review` 能力，或其他经批准、可审计的接口可将经核对的新摘要写入外部引用元数据。不得手改锁，不得用 upgrade 刷新摘要，也不得删除文件绕过冲突。
6. 未来该接口必须绑定单一显式路径、锁内旧摘要、重新读取的新摘要和复核记录；只改外部引用摘要，不触碰模板/项目正文/任务状态。摘要不提供身份认证，任何身份或签名验证需独立可信根批准。完成后重跑 audit，并证明除锁中允许的引用字段外项目文件字节/模式/mtime不变。

例外：`.maef/HANDOVER.md` 若通过 `maef project handover --create` 显式追加，现有实现会在该受支持操作成功后更新其项目自有引用摘要。普通编辑该文件仍会触发漂移；不能把此例外泛化到其他路径。

## 2. 首批原生 Codex MVP 候选方式

候选方式为一次只读、单 Agent 的原生 Codex 会话，用于 M0 允许的检查与证据整理。第一批不调用 MAEF scheduler/lease/runner，不分派子 Agent，不启动项目命令以外的自动化，也不声称正式任务被 MAEF 执行。

| 项目 | 候选范围 |
|---|---|
| 现在可写 | 仅本评审资料目录 `engineering/reports/maef-m1-trial/mvp/**`；不触碰工程规则或任务数据 |
| 未来 profile（需批准） | 新增 `.codex/agents/maef-m0-readonly.toml`；不改 `.codex/config.toml`，不覆盖现有 `.codex/agents/*.toml` |
| Codex 本地会话产物（需批准） | `engineering/reports/m0-remediation/maef-codex-mvp/**`；保存任务输入 SHA、提示/会话标识、原始输出、命令及退出码、变更清单和审查结果 |
| 未来任务记录（需正式治理批准） | `engineering/tasks/M0/UIM-MVP-CODEX-EXEC-001.yaml`；本轮只保留下方草案，不创建该正式文件 |
| 交接 | 只可用 `maef project handover --create` 显式追加 `.maef/HANDOVER.md`；随后用 `--recover` 验证，不手改锁或交接历史 |

宿主能否从新 `.codex/agents/` 文件发现并加载该 profile 尚未证实。静态 TOML 校验或 profile 文件存在均不能证明加载。若实测需修改现有 `.codex/config.toml` 或 `AGENTS.md`，立即停下并另行列出差异和审批前提。加载状态在真实宿主验收前只能标 `CONFIGURED_NOT_HOST_VERIFIED`。

## 3. 最小任务候选验收证据

- 输入 UIM commit SHA 与任务草案摘要。
- 执行前/后的 Git 状态、允许路径变更列表及目标文件 SHA-256、模式、mtime。
- Codex 原生宿主及 agent 发现/加载证据；保存原始会话输出，不将静态配置冒充加载证明。
- 每条检查命令、真实 stdout/stderr 与退出码；`tools/bootstrap/validate.py`、`tests/m0` 和 M0 gate 结果分别保存。
- 交接创建和新进程恢复结果；确认不产生批准、不改任务状态。
- 如果门禁仍 `BLOCKED`，原样保留决定与未满足项；不得降级规则。

正式执行前置条件：UIM 维护者批准 MVP 的只读/写路径与任务定义；ChatGPT 评审契约与验收证据；确认现有 M0 规则允许此种手工原生 Codex 检查。若要求 scheduler/lease/runner 的正式任务执行，则此候选方案不满足，须等待对应能力和接入评审。若宿主需要改现有 `.codex/config.toml`，须另外取得明确授权。以上任一条件未满足前只做 M0 允许的只读检查，不启动本候选任务。
