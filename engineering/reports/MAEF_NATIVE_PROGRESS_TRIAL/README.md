# MAEF 原生协作进度试用核验

核验日期：2026-11-29（Asia/Shanghai）

UIM 基线：`9266ea2805f37d75dccfd68f1e870183aa98f356`

MAEF 最新主线：`e08744d7d82b7ac58d60ac36cff3db7cae13dd60`

实施分支：`integration/maef-native-progress-20261129`

首个集成提交：`095a3d5e41ac9c50fafc814bdd950bf4676ddf75`。

账本 revision 2 提交：`97a831a237065c31940e12684c38e8821ccd29ae`。该追加记录将本次授权接入变更的 checkpoint 绑定至首个集成提交，任务/测试仍为空。

## 结论

- MAEF `origin/main` 已包含 `maef progress init/record/check/recover` 及其项目自有 JSON 进度账本；它不建数据库，不替代正式任务状态，也不执行账本中的测试命令。
- MAEF 原生 Skill 已作为源自 MAEF 主线的项目级副本放入 `.agents/skills/maef-native-development/`。七个 canonical 文件与 MAEF 主线摘要一致；另保留上游 MIT `LICENSE` 和版权归属，不改写 canonical Skill。Codex CLI 发现了该 Skill 的接口元数据，但模型请求超时，未能确认宿主实际调用/遵循 Skill；状态为 **NOT_VERIFIED**。
- MAEF CLI 已在 `/private/tmp` 的 Python 3.11.17 隔离虚拟环境从固定主线归档安装，真实运行 `maef progress` 专项测试 19 项通过。未安装全局 Python 包，也未把该临时环境伪装成 UIM 的可移植安装配置。
- UIM 没有获批可执行的正式任务。`UIM-ENG-BOOT-005` 仍为 `CREATED`、`proposed`、`BLOCKED_PENDING_DEFINITION`，有效路径只有 `engineering/**`。本次没有把它记为已批准或执行中，没有创建业务任务、产品测试或验收证据。
- 按用户明确选用，仅初始化 `.maef/progress.json` 作为**本次接入变更**的协调检查点；账本任务和测试集合保持空，不映射/替换 UIM 正式任务状态。只读恢复应报告无活动任务、无测试证据、阻塞及下一步。
- 没有部署 MAEF project-sidecar 模板或生成 `.maef/framework.lock.json`。只执行了 plan-only：它拟创建该锁与四份模板，并对根 `AGENTS.md`、`HANDOVER.md`、`PROJECT_STATUS.md`、UIM 工程锁及其他现有文件记录项目自有引用摘要。MAEF 当前没有通用引用复核/受控更新命令；因此不应用该计划，不手改任何锁，也不静默接受引用漂移。
- 未改 UIM 产品代码、M0/M1 任务或状态、规范、验收结论、`engineering/framework.lock.yaml`、`engineering/maef_adapter.yaml`、根 `AGENTS.md` 或 `.codex/config.toml`。已有 MAEF 适配状态仍是 `unverified`；本次不声称 scheduler、lease/fencing、runner、签名审批、数据库、Bridge/MCP 或自动合并接入。

## 真实环境与安装核对

- UIM 主工作树起始为干净 `main`，HEAD 与 `origin/main` 均为 `9266ea2`（0 ahead/0 behind）；既有审计、恢复、整改、设计 worktree 均保留。本轮只新建独立 worktree `/private/tmp/uim-maef-native-progress`，未切换或修改 main。
- 提交前重新 fetch UIM `origin/main`，仍为 `9266ea2805f37d75dccfd68f1e870183aa98f356`；与本轮基线相同。
- MAEF 用户工作树起始在干净分支 `feature/m1-deployment-handover`、HEAD `d582693`，相对最新 `origin/main` 落后 30 个提交；该工作区未切换或修改。先 `git fetch origin main`，再用精确的 `origin/main` commit 归档进行安装和核验。其原有 takeover worktree 也保留。
- 系统：macOS ARM64。UIM 没有 `pyproject.toml` 或 Python 版本 pin，只有 `requirements-bootstrap.txt` 声明 PyYAML/jsonschema。系统默认 `python3` 为 3.9.6；MAEF `pyproject.toml` 要求 Python `>=3.11`。本机 `/opt/homebrew/bin/python3.11` 为 3.11.17。
- MAEF README 推荐 `pip install -e .`。本次将 `origin/main` 精确归档到 `/private/tmp/maef-main-e08744d`，在 `/private/tmp/maef-progress-venv` 执行该安装方式，CLI 返回 `maef 0.1.0`。该 MAEF 主线提交尚未体现为 UIM 的正式锁定依赖；不修改 framework lock。
- MAEF 主线 Skill 同步检查 `scripts/verify_skill_sync.py` 返回 PASS。UIM 项目级副本保留 MAEF 原始 `sync.json`，7 个 canonical 文件来源 SHA 与主线一致；另附上游 MIT 许可文本。外部副本不会随 MAEF 更新自动覆盖，后续升级须显式复核和更新。
- 已使用两个原生 Codex 子 Agent 做并行只读核对：一个检查 MAEF 主线 CLI/Skill/引用更新边界，一个检查 UIM 任务批准状态和有效路径。它们没有修改文件、执行项目任务或替代正式独立验收。

## 验证结果与证据

命令原始输出保存在本目录：

- `maef-progress-tests.stdout` / `.exit`：在 MAEF 固定主线快照执行 `python -m unittest discover -s tests -p test_progress.py -v`，19 项通过，退出码 0。
- `maef-skill-sync.json` / `.exit`：MAEF 主线 Skill/源码同步检查通过，退出码 0。
- `uim-validator.stdout` / `.exit`：在 UIM worktree 用隔离 Python 3.11 环境运行 `tools/bootstrap/validate.py`，结构校验通过；报告 15/15 原文缺失或未批准、产品验收仍阻塞，退出码 0。
- `uim-validator-strict.stdout` / `.exit`：严格门禁按设计返回退出码 2，15 份规范缺失和产品验收阻塞未降低。
- `uim-context-validator.stdout` / `.exit`：上下文来源索引检查通过；规范未完整、未批准状态仍保留，退出码 0。
- `uim-m0-tests.stdout` / `.exit`：现有 M0 整改单元测试 8 项通过，退出码 0。
- `codex-skill-probe.json`：第一次宿主探针在沙箱内因 app-server 初始化权限失败；重试后 Skill 元数据被发现，但模型请求多次超时，人工中止重连。故 Skill 文件存在/源摘要一致已核实，宿主实际加载和指令遵循仍未验证。
- `environment-blockers.json`：记录首次系统 Python 缺 PyYAML、错误工作目录下的捕获尝试已纠正，以及 CMake/CTest 在当前机器未安装（退出码 127）。不将这些失败冒充通过。
- `progress-check.json`、`progress-recover-precommit.json`、`progress-before-readonly.sha256` / `progress-after-readonly.sha256`：账本检查、独立 CLI 进程恢复输出和恢复前后账本摘要。对应状态/账本对比退出码文件均为 0。
- `progress-recover-postcommit.json`：在首个集成提交 `095a3d5e41ac9c50fafc814bdd950bf4676ddf75` 之后再次执行恢复。返回 revision 1、当前 HEAD 与该提交一致、空任务/测试列表、明确下一步、两个阻塞、`dirty_paths=[]`、`ready_to_resume=false`；该退出码 1 是预期阻塞。对应 Git 状态和账本摘要对比均为 0，证明读取未写入。
- `progress-recover-revision2.json`：在账本提交 `97a831a237065c31940e12684c38e8821ccd29ae` 后运行恢复，返回 revision 2、当前 HEAD、checkpoint 指向真实集成提交、空任务/测试列表及下一步。阻塞退出码为 1；恢复前后状态/账本摘要对比均为 0。恢复时其他交接报告正等待提交，因此输出如实列出这些 `dirty_paths`；首个集成提交后的 revision 1 核验则在干净树上完成。
- 恢复只读取 Git/账本/证据，不执行任何任务测试或记录命令；无获批任务时状态保持阻塞。
- “恢复”验证范围是另一个 MAEF CLI 进程读取已提交账本；没有将它描述成新 Codex 对话自动恢复。Skill 宿主加载和新 Codex 会话恢复均未验证。
- `skill-files.json`：MAEF 主线与 UIM Skill 副本的逐文件 SHA-256 比较，canonical 文件 7/7 一致，另附 MIT 许可文本摘要。

以上 MAEF 专项测试证明的是 MAEF 主线自身的账本代码行为，不是 UIM 产品验收，也不代表 MAEF/UIM 正式适配通过。

提交前原生子 Agent 只读独立复核发现：Skill 副本最初未随带 MIT 许可文本，且 `SHA256SUMS` 有两项因报告后续更新而失配。已补许可证并在最终文件稳定后重算摘要；其余审查项未发现阻断。该复核不是身份认证、正式维护者审批或产品验收。

## 后续安全入口

先读本报告及 `.maef/progress.json`，再运行 `maef progress check --project <UIM-Git-root>` 和 `maef progress recover --project <UIM-Git-root>`。两者只读。进入正式任务演示前，维护者须提供/批准可执行的 UIM M0 任务及有效写入范围；继续使用现有任务 ID，按批准的需求、依赖、路径和测试填入账本，不改变正式状态权威。MAEF project-sidecar 仅在其项目引用受控更新问题解决后重新评估。
