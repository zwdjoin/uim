# CORE-001/002 首批开工条件评估

状态：基于现有 M0 核验并叠加 2026-12-03 CORE-001 单批授权后的范围评估；不改变 gate policy、不关闭 M0 条目。CORE-001 本批可按已批准的 L-A/L-B 例外进入执行，完整 M0/M1 仍未验收。授权登记见 `engineering/recovery/product-mvp/AUTHORIZATION.json#core_001_batch`；PR #28 授权基线 Head `638170be46866f869ed056b1a12fa7f8bcf657ef`。

## 判定依据和时点

- 最近可复用的结构核验：171 tasks / 542 edges / 80 candidate REQ / 80 candidate TC；结构关系通过。当前 CORE-001/002 仍为 `CREATED`、`definition_status: proposed`、`BLOCKED_PENDING_DEFINITION`，均依赖 `UIM-ENG-GATE-M0`，允许写路径仅 `core/runtime/**`。见 `engineering/tasks/M1/UIM-ENG-CORE-001.yaml`、`...CORE-002.yaml`。
- 既有门禁实测：source freeze 报告 15/15 原件缺失或未批准；候选验收未实现，MAEF/Codex 未验证；`tools/m0/gates.py` 返回 BLOCKED，`formal_acceptance:false`，并列 sources、baseline、contract_review、task_definitions、executable_acceptance、maef、runner、framework_e2e、independent_review、M0-A01…A10、G0…G11。该结果是候选门禁评估，不是 M0 验收。
- `tools/bootstrap/validate.py:28` 来源门禁把非 `FULL_ORIGINAL`、未批准、无摘要或摘要不符列为缺失；`:32` 的 `--strict` 当前无条件退出 2，直至正式验收策略实现。两项限制不同：一个核对来源，一个阻止正式完成状态。
- `engineering/recovery/product-mvp/CR-M0-006.source.yaml` 仍为历史提案，原基线/摘要和既有 S4 授权均保留；当前没有通用 `engineering/change_requests/CR-M0-006.yaml`。本批通过维护者本轮明确授权登记为局部 L-A/L-B 例外，范围见 [CR-M0-006 CORE-001 附录](CR-M0-006-CORE-001-ADDENDUM-CANDIDATE.md) 与授权 JSON。不据此改写原 CR、全局路径或其他批次。L-C 完整门禁保持。

## 条件分层

|类别|当前项目条件|首批开工判定|后续动作|
|---|---|---|---|
|A. 开始产品实现前必须满足|本批直接依赖的五份候选准确版本/摘要、CORE-001 ABI/测试/路径闭包和单批授权|**维护者已批准本批范围，修订版须完成独立复核及 CI。** 全局 15 份来源状态仍未通过；本批准只用于 CORE-001，不改 source_manifest。|绑定候选 SHA、批准来源/适用范围；独评后进入本批实施。|
|A|本批任务定义、依赖、交付、精确断言、失败处理和逐文件写集；harness 在本批先落地后运行|**单批定义和九路径已批准。** 正式任务 YAML 仍 CREATED/proposed/BLOCKED；测试代码尚未实现，target 当前不存在。|保持正式任务全局状态不变；先实现 harness 再运行，不预先标 executable 或 PASS。|
|A|正式 MAEF Runner 未验证时使用本批 L-A 原生 Codex 例外，绑定分支/输入/worktree/build/test/reviewer/期限|**本批例外已明确批准。** Runner 仍未验证；不伪造 lease/fencing，完整 MAEF 兼容仍属正式门禁。|仅在授权九路径和有效期内执行；到期、撤销或越界时停止。|
|A|本批直接依赖闭包和风险边界|**本批范围已批准；具体修订版通过独立复核后进入实现。**重大契约变化不在批准内。|仅执行获批闭包，不扩展产品目标。|
|B. 可与产品开发同步完成|按已批准的测试设计将 TC-CAND-001/003/078/006 落为具体测试代码、构建目标与报告采集|可以和实现分阶段完成，但测试需求、断言、命令及独立证据约定应在 A 阶段确定。|每批先接测试 harness，再实现相应行为；失败留档，不以候选 JSON 取代运行结果。|
|B|不属于首片直接依赖的其他 10 份规范评审：SPEC-003/004/ARCH-002；SPEC-005/006/007/008；SPEC-009/PLAN-001/DEV-001|在 CR-M0-006 L-B 及维护者确认的依赖闭包获批后，不应全部冻结才开始 Core；这些领域在触及相应功能前仍须解决。|保留原门禁总体状态；不要提前把其他领域引入 CORE-001/002。
|B|MAEF Runner / framework E2E 完整接入|只有在明确 L-A 手工例外时可不作为首片开工前置；不能视为已完成、不能授予超出该批任务的权限。|完整 runner、可信版本及正式适配仍按 CR-M0-005、M0-A07/A10 和后续 gate 验证。|
|C. 产品实现后才能完成|CORE-001 在本批实现 harness 后，于实际产品提交执行 C11 编译/链接、两实例隔离、故障注入、失败清理及生命周期检查；对象池 N+1 只在后续 CORE-002 批次运行|开工前需批准具体测试计划、输入、断言、失败判定和拟议命令；target 由本批先实现，实际 PASS 需产品代码完成后产生，不能前置。|将 CI/CTest/ASan/UBSan 输出绑定实际产品 commit；CORE-001 与 CORE-002 分开，结果与历史 S1–S4 实验分开。|
|C|目标平台/HAL 真机适配和真实板级验证|当前目标板和工具链未确定，不能用它阻塞纯 C11/Simulator Core 首片，也不能声称已验证虚实复用。|对宣称的目标平台提供独立构建/运行证据；未声明平台则标 UNKNOWN。|
|D. 完整 M0 / 后续阶段验收|M0-A01…A10 完整关闭、适用 15 份来源/批准、完整正式门禁、可信 MAEF 兼容与恢复、独立验收；G0–G11 完整验收|不等同 CORE-001/002 单批开工条件；CR-M0-006 L-C 提案明确局部 A/B 通过不能被说成 M0/M1/ACCEPTED。|保持当前正式 Gate-M0 BLOCKED，直到依原流程获得证据与批准。Simulator 百实例、端到端自治、网络/任务/安全完整场景属相应后续需求验收，不塞入 Core 首片。|
|E. 重复/循环/不明确|所有 15 份全局来源状态与首批 5 份直接依赖混为一谈|容易迫使与 Core 无关领域先冻结；当前按维护者已批准 L-B 限定本批闭包。|不删全局来源项、不更改 source_manifest 状态、不降低 L-C。|
|E|“测试设计/入口计划”与“可运行测试/实际通过”混为 `executable_acceptance`|开工前批准具体输入、断言、失败条件和拟议命令；本批先实现 harness，再实现产品代码并运行。实际 PASS 不作为开工前置。|分别记录设计批准、harness 实现、绑定产品提交的真实运行结果；不得提前标 executable=true 或 tests passed。|
|E|MAEF Runner、Codex CLI 与正式验收引擎混为同一个 gate|M0-A07/A10 的工具链可核验、runner 执行、framework E2E、正式验收 authority 是不同证据。|本批受控 Codex 是明确批准的 L-A 单批例外；正式 Runner/Framework E2E 和完整验收仍未完成。|
|E|`strict` 与结构/source 检查结果混淆|strict 固定 exit 2，不是本地修复一条需求/测试即可通过；来源合格也不会更改此逻辑。|不改 `--strict`；由 CR-M0-004 单独评审正式验收策略。CR-M0-006 L-C 明确 strict 继续 exit 2。|

## M0-A01…A11 对首批 Core 的逐项映射

以下映射复用 `engineering/reports/M0_AUDIT_REPORT.md` 与 `engineering/M0_REMEDIATION_PLAN.md` 的现有编号；“不阻塞本批”不表示问题关闭，仍保持现有状态。

|审计项|首批 Core 影响|分类|处理边界|
|---|---|---|---|
|M0-A01 规范来源缺失|SPEC-001/002、ARCH-001、CONTRACT-001、TEST-001 是本批直接依赖；余下 10 份不是 CORE-001 输入|A（本批直接闭包）+ D（完整来源基线）|五份已批准候选只对本批有效；其余仍进入完整 M0 来源验收|
|M0-A02 任务定义不足|CORE-001 本批路径、依赖、交付物与验收已形成获批定义；CORE-002 后续|A|正式全局 task YAML 仍 CREATED/proposed/BLOCKED；不可据本地授权自动改状态|
|M0-A03 验收不可执行|TEST-001 设计断言已批准，但产品测试代码和 targets 尚未实现|A（设计/断言）+ C（实跑）+ D（完整产品验收）|在授权九文件内实现 harness；实际结果须绑定产品提交；80项完整覆盖仍依完整验收处理|
|M0-A04 时间 Schema/ABI 越界|本批 CORE-001/002 当前依赖不含公共时间或 deadline API|D；如把时间纳入直接依赖则升级 A|首片明确排除时间/Timer API；涉及前先完成 CR-M0-001 及公共 ABI 专项批准|
|M0-A05 跨表示语义缺口|当前首片无公开时间、单位转换或序列化依赖|D；新增对应接口则升级 A|限定首片不冻结这些无关表示；不能借本 PR 关闭冲突|
|M0-A06 写路径不匹配|全局 `core/runtime/**` 不含公共头文件、测试、构建文件|A（本批例外）+ D（全局路径整改）|本批九个文件已按单批例外授权；不改变原 CR-M0-002 或其他任务路径|
|M0-A07 MAEF 兼容未核实|AGENTS 仍要求正式 MAEF 调度；本批执行方式已获 L-A 例外|A（本地批次例外）+ D（正式框架兼容）|本批可使用受控原生 Codex；正式 Runner/MAEF 兼容仍未完成|
|M0-A08 门禁脚手架固定阻塞|当前 strict 不提供局部批次成功状态|E（状态/范围不匹配）+ D（正式门禁）|保持 strict exit 2；不把它改成批次 gate，也不把局部通过等同 M0，通过 CR-M0-004 另行处理完整引擎|
|M0-A09 状态边界未冻结|Core 生命周期状态机是直接产品契约；MAEF task/lease 状态不是产品状态|A（产品状态机）+ D（框架/验收状态）|首片冻结自身状态转换且不修改工程任务状态/框架 Schema；完整状态模型另评审|
|M0-A10 工具存在不等于执行兼容|是否由 MAEF runner 执行或批次例外直接影响开工授权|A（授权方式）+ D（端到端正式兼容）|绑定真实执行方式；不伪造 revision/lease/fencing，完整真实 Codex/MAEF 兼容验证留在正式门禁|
|M0-A11 Core/Simulator 等产品未实现|这是预期产品工作，不是先要求产品实现已完成的前置|C|按已批准批次实现并在产品提交运行 CORE 测试；百实例 Simulator 和其他产品闭环归后续需求|

## 逐项最小开工方案

1. 五份候选的 CORE-001 使用范围、SPEC-001 RECONSTRUCTED 属性、ABI/测试定义已按本轮授权形成；准确 SHA 和独立复核绑定于 PR #28 最终 Head。
2. CORE-001 直接需求、交付物、九文件 write set 和 CMake/CTest 命令已登记为单批授权；不改变正式 CR-M0-002/global task YAML 的其他路径和状态。
3. 测试设计已批准，harness 尚需在九路径内实现；所有 PASS 只在实际产品提交上运行后产生。
4. L-A/L-B 例外、独立 Reviewer、隔离 Worktree、外部 build root、期限和撤销条件已登记；旧 `CR-M0-006.source.yaml` 不改写，也不伪造 lease/fencing。
5. 实现只做 CORE-001 当前闭包；历史 S1 用于参考，不冒充产品完成。实际运行、失败修复和复测均绑定提交并由独立 Reviewer 检查。
6. 单批交付只能说明该批产物及验证结果。GATE-M0、strict exit 2、M0-A01…A10 和 G0–G11 状态保持现状；完整验收另走 CR-M0-004/005 与既有决策。

### 可作出的准确结论

- 是否必须冻结全部 15 份规范才能写第一行 Core 代码：**不需要**。维护者已批准五份直接依赖候选用于 CORE-001 单批；其余来源仍属完整 M0。
- 当前是否存在可直接执行的 CORE-001 本地批次：**是，范围限于本地单批授权**；正式全局 CORE-001 仍 CREATED/proposed/BLOCKED，不能伪造 READY。
- MAEF Runner 是否必然是首批实现唯一执行方式：**本批不需要**。本批受控原生 Codex L-A 例外已明确批准；正式 MAEF Runner 仍未验证。
- 测试是否要在开工前 PASS：**否**。开工前需批准可执行的测试定义与命令；测试运行并通过必须在实现后、提交绑定地验证。
- 本建议是否修改当前 M0 门禁：**否**。只请求维护者审核批次分层及授权，原 `strict`、全量 M0 与 G0–G11 保持不变。

## 本轮维护者决议后的批次准备状态（2026-12-03）

维护者本轮已正式授权 CORE-001 单批：五份候选的 CORE-001 依赖闭包、ABI/测试定义、九个精确产品路径及 L-A/L-B 原生 Codex 例外。输入/批准来源、修订摘要、有效期和撤销条件见 `AUTHORIZATION.json#core_001_batch`；原 `CR-M0-006.source.yaml` 的 SHA-256 `4b1c741e…` 及既有 S4授权保留。单批授权不把正式任务 YAML 改成 READY，也不改完整 L-C。M0/M1、A01–A11、G0–G11、strict exit 2 及完整验收仍保持阻塞/未通过。

拟议 CORE-001 命令依赖新增 CMake target；当前测试代码不存在、不可执行、NOT_RUN。授权批次需先在九路径内添加 harness，再实现生命周期并实跑。对象池 N+1、Provider/Virtual HAL/Simulator、异步取消和迟到回调均后置。

## 已落实的最小知识修正与证据

本轮依维护者授权修改了以下三份当前摘要/路线知识文件；历史正文和快照均保留，未修改正式 REQ、任务 YAML、契约、门禁或验收状态。

|文件|已修正|来源与边界|
|---|---|---|
|`PRODUCT_ROADMAP.md`|REQ046–050 归入分布式任务协作；REQ055–060 归入 Identity/Trust，显式标明 REQ055 身份主体绑定；依真实 DAG 把 CORE-008/CAP-001基础、SIM kernel、HAL Runtime Host/Virtual Discovery、CAP自动发现分层|对应 `PRODUCT_CAPABILITIES.md` Task/Identity 能力映射与 `engineering/tasks/M1/UIM-ENG-CORE-008.yaml`、`CAP-001/002`、`SIM-001…004`、`HAL-002/003` 依赖字段；未升级候选需求或任务状态|
|`HANDOVER.md`|仅替换顶部当前摘要；记录 PR #28 与 CORE-001 单批授权状态，保留旧历史|实时 GitHub/Git 和本轮明确维护者授权；历史会话交接全文保留为当时快照|
|`PROJECT_STATUS.md`|更新当前 main/PR、批次授权及产品/实验/验收边界，含 REQ 领域和依赖 DAG 摘要|PR27 已合并 b2dd37…；PR28 本批评审中；正式任务仍 CREATED/proposed/BLOCKED；S1–S4仍为实验，M0/M1不变|

实际 DAG 顺序：CORE-008 Provider Registry 依赖 CORE-001/003；CAP-001依赖CORE-008；SIM-001/002→SIM-003→SIM-004；HAL-002 Runtime Host依赖CORE-007和SIM-004；HAL-003 Virtual Discovery依赖CORE-008和HAL-002；CAP-002自动发现依赖CAP-001和HAL-003。Simulator kernel可独立于Provider Registry在自身门禁满足后并行，Runtime Host不能跳过CORE-007/SIM-004前置。
