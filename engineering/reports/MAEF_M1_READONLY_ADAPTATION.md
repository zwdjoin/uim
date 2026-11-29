# MAEF M1 对 UIM 的只读适配评估

状态：只读评估及独立 review worktree 受控试用；不是 UIM 正式适配批准、M0 验收、业务验收或框架版本升级。原 UIM checkout 未修改；UIM 专属试用内容仅在本 review 分支。

## 评估绑定

- UIM 本地仓库：`/Users/zwd/work/project/uim/uim-bootstrap-v0.1.0`
- UIM 基线：`9266ea2805f37d75dccfd68f1e870183aa98f356`（`main...origin/main`，评估开始时工作区干净）
- MAEF M1：PR [#4](https://github.com/zwdjoin/maef/pull/4)，试用时的基线提交 `6a1beb334634937b211e6b238e1f8162e662cffd`；该提交的 Python 基础及 contracts 六项矩阵和文档检查成功。PR 仍 OPEN，尚未合入 `main`。
- MAEF project-sidecar 适配 PR [#5](https://github.com/zwdjoin/maef/pull/5)，固定试用提交 `0c6206859494bc5b40f8ff45bade01a3e518fcd5`；PR 独立于 UIM PR，未合并。该 SHA 的全量维护测试本地通过；PR云端检查状态见单独交接。
- MAEF M1 功能提交：`82f60645b85ce31486b76a285aff41908d8ccd70`；实现代码运行版本仍为 `0.1.0`。
- 独立试验副本：`/private/tmp/uim-m1-trial-worktree`，分支 `review-maef-m1-trial`，起点为上述 UIM commit；不与用户原工作区共享可写文件。正式计划、命令输出、原件摘要和前后快照已归档在 `engineering/reports/maef-m1-trial/evidence/`。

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

## project-sidecar 适配前的只读 M0 探针（历史记录）

以下记录只描述新增 sidecar profile 前的探针，随后发现的 profile 冲突准确保留；其“未 apply/未交接”结论由下方 `project-sidecar 实际试用` 的独立证据补充，不代表当前 worktree 状态。

首次只读探针在 `/private/tmp/uim-m1-trial-worktree` 使用 Python 3.11.17 和 UIM `requirements-bootstrap.txt`（PyYAML 6.0.4、jsonschema 4.26.0），实际执行：

| 命令 | 退出码 | 观察结果 |
|---|---:|---|
| `python tools/bootstrap/validate.py` | 0 | 171 tasks、542 edges、80 candidate requirements、80 candidate test records 的结构检查通过；输出 source freeze `BLOCKED (15/15 originals missing or unapproved)`，product acceptance `BLOCKED`。 |
| `python -m unittest discover -s tests/m0 -v` | 0 | M0 整改测试 8 项通过。 |
| `python tools/m0/gates.py` | 2（预期） | `decision=BLOCKED`，`formal_acceptance=false`；source、baseline、contract review、task definitions、executable acceptance、MAEF/runner/framework E2E、independent review、A01-A10及G0-G11均未满足。 |

试验开始于临时 UIM commit `9266ea2`；运行后 `git status --short --branch` 仍为 `## m1-readonly-adaptation`，`git diff --exit-code` 与 staged diff 均无变化。系统 Python 3.9 首次运行因缺少 PyYAML/jsonschema 产生导入错误；随后在 `/private/tmp` 新建 Python 3.11.17 虚拟环境、按项目 requirements 安装依赖并重跑，结果如上。初次环境错误没有计作测试失败或通过。

当时实际执行的是**只读 M0 工程检查任务**，不是 MAEF task scheduler/lease/runner 执行，也未创建或接受 UIM 任务。该早期探针的 M1 handover 因部署冲突而未执行；后续 sidecar 试用重新验证资料部署和文件 handover，但仍不构成 MAEF 运行时接入证明。

## 初始只读探针结论（后续试用补充见下节）

1. **M1 框架能力：通过限定验收。** 证据是 MAEF M1 本地全量维护套件、原参考回归、原件完整性、源码外 wheel 与 PR #4 最新 head CI。此结论仅适用于 M1 实现范围，不代表 UIM 接入或生产批准。
2. **UIM 文件适配：旧 profile 探针阻断。** 两种旧 profile 均因既有正式文件冲突而按契约停止；后续仅通过新增的 project-sidecar 做独立受控试用，旧冲突规则未变。
3. **UIM 运行适配：未接入/未验证。** M1 不实现 UIM 任务状态映射、可信签名、Runner、fencing、outbox 或验收引擎；framework lock 与 adapter 映射保持未验证。
4. **UIM M0/业务验收：仍 BLOCKED。** 本次通过的 8 项是整改工具测试，不关闭任何 M0 action，不代表产品或业务验收。
5. **下一步：** 审查独立 UIM 试用 PR；只有 UIM 维护者审查和另行批准后，才可考虑将该适配纳入 UIM 正式分支。不要将临时 review worktree 的部署理解为正式升级。

## project-sidecar 实际试用（独立 review worktree）

MAEF 固定输入为 commit `0c6206859494bc5b40f8ff45bade01a3e518fcd5`。只读计划退出码0，计划SHA-256为 `67e0d064fa0ded306abdddd2e6de24ed3be39bdfb10300881bbebb9893c25cc2`。entries 仅创建 `.maef/framework.lock.json` 与四个 `.maef/templates/*`；`.maef/STATUS.md`、`WORKLOG.md`、`HANDOVER.md` 三个 guard 均为 `guard_absent`。没有冲突、没有 `user_seeded`，宿主状态 `NOT_CONFIGURED`。显式 apply 成功，`user_seed_files=[]`。部署审计 `CLEAN`，handover create 后 fresh CLI process 的 handover recover 成功，审计仍 `CLEAN`。

apply 前后对比确认 334 个已跟踪文件的字节、模式、mtime 均未变化；列入引用的根 `AGENTS.md`、`.codex/config.toml`、README/CONTEXT/PROJECT_STATUS/HANDOVER 与 `engineering/*` 正式清单文件摘要一致。部署只创建模板、锁及 runtime journal/lock；terminal journal 已按 explicit clean 清理，空的临时 deploy mutex 也在没有活动进程后清理；handover 是随后显式项目写入，已在 framework lock 中按 owner=project 记录摘要。现有正式文件没有进入 MAEF journal writes。原 UIM checkout `9266ea2805f37d75dccfd68f1e870183aa98f356` 未修改。

按 `UIM-ENG-BOOT-001` 的允许范围运行了只读结构验证：`tools/bootstrap/validate.py` exit 0，171 tasks/542 edges/80 candidate requirements/80 candidate test records 结构通过，但 source freeze 仍 `BLOCKED (15/15 originals missing or unapproved)`，product acceptance 仍 `BLOCKED`。`python -m unittest discover -s tests/m0 -v` 8项通过。`tools/m0/gates.py` exit 2，`decision=BLOCKED`、`formal_acceptance=false`；没有运行MAEF scheduler或修改任务状态，`UIM-ENG-BOOT-001` 仍为 `CREATED`。该检查是工具检查，不宣称 scheduler 对该任务执行成功。

证据索引：`engineering/reports/maef-m1-trial/evidence/`，包括初始旧profile计划和原始摘要、sidecar plan/apply/audit、前后快照、bootstrap/test/gate stdout/stderr、handover create/recover。报告、计划及检查结果留在本UIM review分支，不作为UIM正式状态批准。

后续引用变更复核流程和 Codex MVP 候选见 `engineering/reports/maef-m1-trial/mvp/REFERENCE_UPDATE_REVIEW.md` 与 `UIM-MVP-CODEX-EXEC-001.yaml`。草案未注册为任务、没有激活 profile，也没有改变 M0 规则；正式引用重绑定能力当前不存在，普通外部引用漂移必须继续阻断。

## 分项结论

- A. **MAEF M1 通用部署/恢复：本地验收通过，云端 CI 以 PR #5 最新 head 为准。** 细节见 MAEF 维护仓库 `quality/reports/project-sidecar/verification.json`。
- B. **UIM 资料部署/文件交接：临时 review worktree 验收通过。** 仅 sidecar 模板/锁和显式 handover 被写入；未修改 AGENTS/config，未证明资料被宿主实际加载。
- C. **scheduler/lease/fencing/runner：未接入或未验证。** 本轮未伪造租约或令牌；MAEF CLI 只做资料部署和文件交接。
- D. **UIM M0/业务验收：仍阻断。** gate 的真实决定为 `BLOCKED`，exit 2，`formal_acceptance=false`；15/15 正式原件缺失或未批准，业务接受及 MAEF/runner 证据不足。资料接入没有改变该结论。

UIM PR #1 云端 CI：Ubuntu/macOS bootstrap 结构检查、向量检查及 CMake 构建/ctest 全部成功；`freeze-readiness` 在 `python tools/bootstrap/validate.py --strict` 失败，符合当前15/15规范缺失/未批准的治理阻断，不能将其标成全面 CI 通过。逐项结果见 `engineering/reports/maef-m1-trial/evidence/trial/uim-pr-ci.json`。不为使 CI 变绿而放宽 freeze 门禁。

未验证项：真实 Codex profile/资料加载；MAEF 运行时任务领取、lease/fencing/runner 对 UIM 的端到端适配；UIM 正式规范恢复、独立验收和产品功能；非合作写进程和多文件崩溃原子事务。D1-D3、UIM framework lock、M0 与产品状态均未改变。
