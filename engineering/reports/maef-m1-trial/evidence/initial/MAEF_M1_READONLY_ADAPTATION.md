# MAEF M1 对 UIM 的只读适配评估

状态：只读评估与临时 worktree 探针；不是 UIM 适配批准、M0 验收、业务验收或框架版本升级。原 UIM 仓库未修改，未 apply 部署计划，未变更任务状态。

## 评估绑定

- UIM 本地仓库：`/Users/zwd/work/project/uim/uim-bootstrap-v0.1.0`
- UIM 基线：`9266ea2805f37d75dccfd68f1e870183aa98f356`（`main...origin/main`，评估开始时工作区干净）
- MAEF M1：PR [#4](https://github.com/zwdjoin/maef/pull/4)，最新检查提交 `6a1beb334634937b211e6b238e1f8162e662cffd`；该提交的 Python 基础及 contracts 六项矩阵和文档检查成功。PR 仍 OPEN，尚未合入 `main`。
- MAEF M1 功能提交：`82f60645b85ce31486b76a285aff41908d8ccd70`；实现代码运行版本仍为 `0.1.0`。
- 独立试验副本：`/private/tmp/uim-m1-trial-worktree`，临时分支 `m1-readonly-adaptation`，起点为上述 UIM commit；不与用户原工作区共享可写文件。

## UIM 当前接入状态

- `engineering/maef_adapter.yaml`：`status: unverified`、`implementation: external_maef`、`interface_mapping: null`、`fallback: manual_m0_only`。
- `engineering/framework.lock.yaml`：`status: unverified`、`version: null`、`git_commit: null`；所需运行能力列有 task DAG、持久状态、原子领取、lease、Codex runner、Git worktree、checkpoint、event log、outbox、quality gate、acceptance engine。
- 历史 `engineering/reports/MAEF_COMPATIBILITY.md` 记录的 MAEF 0.2.5 来自 development fixture，来源/产物证明不可信，且 UIM 与 MAEF 结果契约有映射缺口。M1 PR 不能据此更新正式 framework lock。
- UIM 的根 `AGENTS.md` 与 `.codex/config.toml` 已有项目自有规则和设置。UIM `AGENTS.md` 要求正式任务经 MAEF 调度、验证 revision/lease/fencing/worktree/allowed paths；当前适配器仍为 `manual_m0_only`，运行时闭环尚未接入。
- `engineering/M0_ACTION_ITEMS.yaml` 将 A01-A10 标为未正式关闭；`PROJECT_STATUS.md` 标记 M0 `BLOCKED`。README、VALIDATION_REPORT 与来源清单显示 15 份正式规范全文缺失/未批准，候选测试不等价于产品验收。

## M1 只读部署计划探针

使用 PR #4 功能分支的 CLI，以 `single-agent` 默认 profile 和 `codex-collaboration` profile 分别对独立 worktree 生成计划；均未传 `--apply`。计划命令退出码均为 0，表示计划已生成，不表示部署成功。

| Profile | 计划冲突 | 计划创建项 | 结果 |
|---|---|---:|---|
| `single-agent` | `AGENTS.md` | 9 | 不允许 apply；M1 文件所有权契约要求冲突停止 |
| `codex-collaboration` | `AGENTS.md`、`.codex/config.toml` | 10 | 不允许 apply；不得覆盖或合并既有 Agent 规则/模型设置 |

计划摘要：single-agent `3649122ea11f0a166f1654ee913711d14750915de8903cb959a43361377e6b61`；codex-collaboration `89551466e7d3695c3d5aad615bd191bcb8be1dbba93385cc80faf8dcd137bd63`。结果 JSON 位于临时目录 `/private/tmp/uim-m1-deploy-plan.json` 与 `/private/tmp/uim-m1-codex-plan.json`。

因此，M1 对无冲突临时项目的本地/CI功能验收与 UIM 接入是两个独立结论：M1 的部署、升级、恢复、handover 能力已通过其维护套件及最新 PR CI；UIM 项目部署尚未通过，也没有任何目标文件被写入。根 `AGENTS.md` 与可选 profile 的 `.codex/config.toml` 冲突是明确的安全停止条件。

## 隔离 worktree 的只读 M0 任务试用

在 `/private/tmp/uim-m1-trial-worktree` 中，以 Python 3.11.17 和 UIM `requirements-bootstrap.txt` 安装依赖（PyYAML 6.0.4、jsonschema 4.26.0），实际执行：

| 命令 | 退出码 | 观察结果 |
|---|---:|---|
| `python tools/bootstrap/validate.py` | 0 | 171 tasks、542 edges、80 candidate requirements、80 candidate test records 的结构检查通过；输出 source freeze `BLOCKED (15/15 originals missing or unapproved)`，product acceptance `BLOCKED`。 |
| `python -m unittest discover -s tests/m0 -v` | 0 | M0 整改测试 8 项通过。 |
| `python tools/m0/gates.py` | 2（预期） | `decision=BLOCKED`，`formal_acceptance=false`；source、baseline、contract review、task definitions、executable acceptance、MAEF/runner/framework E2E、independent review、A01-A10及G0-G11均未满足。 |

试验开始于临时 UIM commit `9266ea2`；运行后 `git status --short --branch` 仍为 `## m1-readonly-adaptation`，`git diff --exit-code` 与 staged diff 均无变化。系统 Python 3.9 首次运行因缺少 PyYAML/jsonschema 产生导入错误；随后在 `/private/tmp` 新建 Python 3.11.17 虚拟环境、按项目 requirements 安装依赖并重跑，结果如上。初次环境错误没有计作测试失败或通过。

这次实际执行的是**只读 M0 工程检查任务**，不是 MAEF task scheduler/lease/runner 执行，也未创建或接受 UIM 任务。M1 的 handover 命令因部署被冲突阻断、`.maef` 尚未建立而未执行。因此本试用可确认 UIM 检查命令本身在隔离环境能运行并保持工作树不变，但不能作为 MAEF 对 UIM 的运行接入成功证明。

## 兼容结论与推荐下一步

1. **M1 框架能力：通过限定验收。** 证据是 MAEF M1 本地全量维护套件、原参考回归、原件完整性、源码外 wheel 与 PR #4 最新 head CI。此结论仅适用于 M1 实现范围，不代表 UIM 接入或生产批准。
2. **UIM 文件适配：当前阻断。** 两种 profile 均因既有正式文件冲突而按契约停止；不得自动拼接、覆盖、移动或绕过冲突。
3. **UIM 运行适配：未接入/未验证。** M1 不实现 UIM 任务状态映射、可信签名、Runner、fencing、outbox 或验收引擎；framework lock 与 adapter 映射保持未验证。
4. **UIM M0/业务验收：仍 BLOCKED。** 本次通过的 8 项是整改工具测试，不关闭任何 M0 action，不代表产品或业务验收。
5. **后续最小安全任务：** 由 UIM 维护者先确定原 `AGENTS.md` 与 `.codex/config.toml` 的保留/适配方式，再另行明确一个允许路径、输入 SHA、命令及验收条件的只读或候选任务；之后在新 worktree 重做 M1 plan。只有计划无冲突且取得适用授权，才进行显式 apply/handover 和下一次真实任务试用。不要把当前计划通过解释为已部署。

未验证项：真实 Codex profile 加载；MAEF 的运行时任务领取/lease/fencing/runner 对 UIM 的端到端适配；UIM 正式规范恢复、独立验收和产品功能；部署 apply/升级/恢复/handover 对 UIM 的集成。D1-D3、UIM framework lock、M0 与产品状态均未改变。
