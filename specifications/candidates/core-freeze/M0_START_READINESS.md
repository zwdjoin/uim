# CORE-001/002 首批开工条件评估

状态：基于现有 M0 核验和 CR-M0-006 提案的范围评估；不改变 gate policy、不关闭 M0 条目、不授权产品实现。当前分支基线 `b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`。

## 判定依据和时点

- 最近可复用的结构核验：171 tasks / 542 edges / 80 candidate REQ / 80 candidate TC；结构关系通过。当前 CORE-001/002 仍为 `CREATED`、`definition_status: proposed`、`BLOCKED_PENDING_DEFINITION`，均依赖 `UIM-ENG-GATE-M0`，允许写路径仅 `core/runtime/**`。见 `engineering/tasks/M1/UIM-ENG-CORE-001.yaml`、`...CORE-002.yaml`。
- 既有门禁实测：source freeze 报告 15/15 原件缺失或未批准；候选验收未实现，MAEF/Codex 未验证；`tools/m0/gates.py` 返回 BLOCKED，`formal_acceptance:false`，并列 sources、baseline、contract_review、task_definitions、executable_acceptance、maef、runner、framework_e2e、independent_review、M0-A01…A10、G0…G11。该结果是候选门禁评估，不是 M0 验收。
- `tools/bootstrap/validate.py:28` 来源门禁把非 `FULL_ORIGINAL`、未批准、无摘要或摘要不符列为缺失；`:32` 的 `--strict` 当前无条件退出 2，直至正式验收策略实现。两项限制不同：一个核对来源，一个阻止正式完成状态。
- `engineering/recovery/product-mvp/CR-M0-006.source.yaml` 是 `APPROVAL_REQUIRED` 的历史候选提案，原基线 `f5e7d7f…`；其 SHA-256 `4b1c741e…` 被既有授权 JSON 固定，本轮保留原字节。当前没有生效的 `engineering/change_requests/CR-M0-006.yaml`。本批基于当前 main `b2dd37a3…` 的精确补充位于 [CR-M0-006 CORE-001 附录候选](CR-M0-006-CORE-001-ADDENDUM-CANDIDATE.md)，approval 仍待维护者确认。L-A/L-B 本批化应用未批准、不生效；L-C 完整门禁保持。

## 条件分层

|类别|当前项目条件|首批开工判定|后续动作|
|---|---|---|---|
|A. 开始产品实现前必须满足|维护者评审并批准直接依赖的确切版本/摘要/边界：SPEC-001 `RECONSTRUCTED` 替代（不得伪装 `FULL_ORIGINAL`）；SPEC-002 v0.1 与 0210b08a amendment 整合；ARCH-001 Core 首片；CONTRACT-001 生命周期/Allocator/同步首片边界；TEST-001 精确行为断言与证据格式|**尚未满足。** 15 份全部正式来源状态不能由本 PR 自动解锁；只有 CR-M0-006 L-B 获批后才能考虑限于这 5 份闭包。|绑定每项依赖准确内容 SHA、批准来源和适用范围；独立评审确切候选版本。D-01…D-10 技术方向已批准，不重复请批。|
|A|批准 CORE-001 任务定义、依赖、交付物、精确断言计划、失败处理和逐文件写集；确认拟议 CMake harness 在 CORE-001 批次内先落地、再实现生命周期产品代码并实际运行|**尚未满足。** 正式任务仍是 CREATED/proposed/BLOCKED。当前拟议 target 不存在；计划命令不可执行，测试代码未实现、未通过。|在任务重新授权中列出逐文件写集；现有 `core/runtime/**` 不覆盖公共 `include/uim/**`、tests 和构建文件。CR-M0-002 状态需核实/批准；不得扩大通配路径。|
|A|若不依赖已验收 MAEF Runner，获得明确的 CR-M0-006 L-A 单批原生 Codex 例外；绑定分支/输入 SHA、隔离 worktree/build root、测试命令、证据、独立 reviewer、时限和撤销方式|**尚未满足。** AGENTS 仍要求 MAEF 调度、revision/lease/fencing。|确认现有历史 CR 授权快照不改写；审阅候选目录中的 CORE-001 CR-M0-006 补充，明确批准 L-A/L-B 及本批范围。没有批准时，不使用手工执行替代正式权限。也不伪造 lease/fencing。|
|A|批准本批明确的直接依赖闭包和风险边界，验证不存在未决的 ABI/状态转换冲突|**尚未满足。** 本 PR 候选仍待评审，且本轮只申请进入维护者评审。|仅逐项满足本批依赖；不得把实现者自选范围当作依赖闭包。|
|B. 可与产品开发同步完成|按已批准的测试设计将 TC-CAND-001/003/078/006 落为具体测试代码、构建目标与报告采集|可以和实现分阶段完成，但测试需求、断言、命令及独立证据约定应在 A 阶段确定。|每批先接测试 harness，再实现相应行为；失败留档，不以候选 JSON 取代运行结果。|
|B|不属于首片直接依赖的其他 10 份规范评审：SPEC-003/004/ARCH-002；SPEC-005/006/007/008；SPEC-009/PLAN-001/DEV-001|在 CR-M0-006 L-B 及维护者确认的依赖闭包获批后，不应全部冻结才开始 Core；这些领域在触及相应功能前仍须解决。|保留原门禁总体状态；不要提前把其他领域引入 CORE-001/002。
|B|MAEF Runner / framework E2E 完整接入|只有在明确 L-A 手工例外时可不作为首片开工前置；不能视为已完成、不能授予超出该批任务的权限。|完整 runner、可信版本及正式适配仍按 CR-M0-005、M0-A07/A10 和后续 gate 验证。|
|C. 产品实现后才能完成|CORE-001 在本批实现 harness 后，于实际产品提交执行 C11 编译/链接、两实例隔离、故障注入、失败清理及生命周期检查；对象池 N+1 只在后续 CORE-002 批次运行|开工前需批准具体测试计划、输入、断言、失败判定和拟议命令；target 由本批先实现，实际 PASS 需产品代码完成后产生，不能前置。|将 CI/CTest/ASan/UBSan 输出绑定实际产品 commit；CORE-001 与 CORE-002 分开，结果与历史 S1–S4 实验分开。|
|C|目标平台/HAL 真机适配和真实板级验证|当前目标板和工具链未确定，不能用它阻塞纯 C11/Simulator Core 首片，也不能声称已验证虚实复用。|对宣称的目标平台提供独立构建/运行证据；未声明平台则标 UNKNOWN。|
|D. 完整 M0 / 后续阶段验收|M0-A01…A10 完整关闭、适用 15 份来源/批准、完整正式门禁、可信 MAEF 兼容与恢复、独立验收；G0–G11 完整验收|不等同 CORE-001/002 单批开工条件；CR-M0-006 L-C 提案明确局部 A/B 通过不能被说成 M0/M1/ACCEPTED。|保持当前正式 Gate-M0 BLOCKED，直到依原流程获得证据与批准。Simulator 百实例、端到端自治、网络/任务/安全完整场景属相应后续需求验收，不塞入 Core 首片。|
|E. 重复/循环/不明确|所有 15 份全局来源状态与首批 5 份直接依赖混为一谈|容易迫使与 Core 无关领域先冻结，CR-M0-006 L-B 提议依赖闭包，但未批准。|最小提案：审批 CR-M0-006 L-B 的逐批闭包，不删全局来源项、不更改 source_manifest 状态、不降低 L-C。|
|E|“测试设计/入口计划”与“可运行测试/实际通过”混为 `executable_acceptance`|开工前批准具体输入、断言、失败条件和拟议命令；本批先实现 harness，再实现产品代码并运行。实际 PASS 不作为开工前置。|分别记录设计批准、harness 实现、绑定产品提交的真实运行结果；不得提前标 executable=true 或 tests passed。|
|E|MAEF Runner、Codex CLI 与正式验收引擎混为同一个 gate|M0-A07/A10 的工具链可核验、runner 执行、framework E2E、正式验收 authority 是不同证据。|现有 `required_gates` 无批次分层，CR-M0-006 尚未批准；在得到范围明确的 L-A 之前，不能自行认为受控 Codex 可替代 MAEF。|
|E|`strict` 与结构/source 检查结果混淆|strict 固定 exit 2，不是本地修复一条需求/测试即可通过；来源合格也不会更改此逻辑。|不改 `--strict`；由 CR-M0-004 单独评审正式验收策略。CR-M0-006 L-C 明确 strict 继续 exit 2。|

## M0-A01…A11 对首批 Core 的逐项映射

以下映射复用 `engineering/reports/M0_AUDIT_REPORT.md` 与 `engineering/M0_REMEDIATION_PLAN.md` 的现有编号；“不阻塞本批”不表示问题关闭，仍保持现有状态。

|审计项|首批 Core 影响|分类|处理边界|
|---|---|---|---|
|M0-A01 规范来源缺失|SPEC-001/002、ARCH-001、CONTRACT-001、TEST-001 是直接依赖；余下 10 份不是 CORE-001/002 直接输入|A（直接 5 份）+ D（完整来源基线）|直接五份须按 CR-M0-003/006 批准来源；其余仍进入完整 M0 来源验收|
|M0-A02 任务定义不足|CORE-001/002 的路径、依赖、交付物与验收仍待定义|A|先定义并批准本批任务；M1–M5 其余任务可后续细化|
|M0-A03 验收不可执行|本批 TC-CAND 仍是 proposed，不表示有行为断言或已运行|A（测试设计/断言）+ C（运行通过）+ D（完整产品验收）|开工前批准具体断言和拟议入口；harness/target 随获批批次实现后才可运行，实际结果绑定产品提交；80 项完整覆盖依原验收处理|
|M0-A04 时间 Schema/ABI 越界|本批 CORE-001/002 当前依赖不含公共时间或 deadline API|D；如把时间纳入直接依赖则升级 A|首片明确排除时间/Timer API；涉及前先完成 CR-M0-001 及公共 ABI 专项批准|
|M0-A05 跨表示语义缺口|当前首片无公开时间、单位转换或序列化依赖|D；新增对应接口则升级 A|限定首片不冻结这些无关表示；不能借本 PR 关闭冲突|
|M0-A06 写路径不匹配|当前 `core/runtime/**` 不含公共头文件、测试、构建文件|A|实施前按 CR-M0-002 逐文件批准 CORE-001/002 路径，不授权 `engineering/**` 或泛化通配|
|M0-A07 MAEF 兼容未核实|AGENTS 仍要求正式 MAEF 调度；无批次例外就不能用手工执行|A（执行方式）+ D（正式框架兼容）|若正式 Runner 未验证，只能先批准 CR-M0-006 L-A 的精确单批原生 Codex 例外；正式 MAEF 兼容仍未完成|
|M0-A08 门禁脚手架固定阻塞|当前 strict 不提供局部批次成功状态|E（状态/范围不匹配）+ D（正式门禁）|保持 strict exit 2；不把它改成批次 gate，也不把局部通过等同 M0，通过 CR-M0-004 另行处理完整引擎|
|M0-A09 状态边界未冻结|Core 生命周期状态机是直接产品契约；MAEF task/lease 状态不是产品状态|A（产品状态机）+ D（框架/验收状态）|首片冻结自身状态转换且不修改工程任务状态/框架 Schema；完整状态模型另评审|
|M0-A10 工具存在不等于执行兼容|是否由 MAEF runner 执行或批次例外直接影响开工授权|A（授权方式）+ D（端到端正式兼容）|绑定真实执行方式；不伪造 revision/lease/fencing，完整真实 Codex/MAEF 兼容验证留在正式门禁|
|M0-A11 Core/Simulator 等产品未实现|这是预期产品工作，不是先要求产品实现已完成的前置|C|按已批准批次实现并在产品提交运行 CORE 测试；百实例 Simulator 和其他产品闭环归后续需求|

## 逐项最小开工方案

1. 维护者先评审本 PR 的五份候选和 [`MAINTAINER_DECISIONS.md`](MAINTAINER_DECISIONS.md)，批准具体版本/摘要/适用范围；SPEC-001 的替代按 CR-M0-003 单列批准，不能将恢复归档标为原件。
2. 核准 CORE-001/002 直接需求与测试映射，定义任务交付物、拒绝路径和逐文件 write set；如果需要公共 C ABI、tests 或 CMake 文件，先按 CR-M0-002 明列授权，而非沿用仅有 `core/runtime/**` 的当前权限。
3. 先批准 TEST-001 的输入/步骤/预期/失败判据/命令和证据字段。允许测试代码与产品代码分批落地；actual PASS 要在实际实现提交上产生。
4. 审阅候选目录的 CR-M0-006 CORE-001 补充并明确批准本批 L-A/L-B、独立 Reviewer、隔离 worktree、构建目录和时限；不改写被旧授权摘要绑定的来源快照。可选受控 Codex 作为单批执行器，只能使用明确授权路径；不声明 MAEF lease/fencing 已存在。
5. 实现时只做 CORE-001 后 CORE-002 的已批准闭包；历史 S1 只用于原型参考。实际命令/失败/重跑都绑定提交并由独立 Reviewer 检查。
6. 单批交付只能说明该批产物及验证结果。GATE-M0、strict exit 2、M0-A01…A10 和 G0–G11 状态保持现状；完整验收另走 CR-M0-004/005 与既有决策。

### 可作出的准确结论

- 是否必须冻结全部 15 份规范才能写第一行 Core 代码：**不一定**。只有维护者批准 CR-M0-006 L-B 后才可依赖精确的首批规范闭包；现在 CR 未批准，现行规则仍生效。
- 当前是否存在可直接启动的 Core 任务：**否**。CORE-001/002 是 CREATED/proposed/BLOCKED，且没有完整任务定义、ABI 写权限或明确单批例外。
- MAEF Runner 是否必然是首批实现唯一执行方式：**提案允许但尚未授权替代路径**。若 CR-M0-006 L-A 被刷新并为该批明确批准，可用受控 Codex 单批执行且不造 lease/fencing；否则依 AGENTS 当前 MAEF 调度规则。
- 测试是否要在开工前 PASS：**否**。开工前需批准可执行的测试定义与命令；测试运行并通过必须在实现后、提交绑定地验证。
- 本建议是否修改当前 M0 门禁：**否**。只请求维护者审核批次分层及授权，原 `strict`、全量 M0 与 G0–G11 保持不变。

## 本轮维护者决议后的批次准备状态（2026-12-03）

维护者决议已明确批准 D-01…D-10 方向、L-A/L-B/L-C 原则及继续准备候选；不等同本候选文件/ABI已批准或 CORE-001 开工。原 `CR-M0-006.source.yaml` 被既有单批授权记录以 SHA-256 `4b1c741e…` 固定，本轮不改写。CORE-001 单批补充材料位于候选审批包，绑定当前 main `b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`，`approval: null`，待维护者确认后再按正式流程更新提案。CORE-001 仍需先批准确切五份候选和 ABI、任务定义、CR-M0-002 逐文件写路径扩权及 CR-M0-006 L-A/L-B 具体应用。完整 L-C 不变：M0/M1、A01–A11、G0–G11 与 strict exit 2 保持阻塞态；无任何正式产品代码获授权。

拟议 CORE-001 命令依赖新增 CMake target，现阶段只是验收定义，不可执行；测试代码不存在、未运行、未通过。首批最多可在批准后运行生命周期、故障清理与 C/C++ ABI 探针；对象池 N+1、Provider/Virtual HAL/Simulator、异步取消和迟到回调均后置。

## 已落实的最小知识修正与证据

本轮依维护者授权修改了以下三份当前摘要/路线知识文件；历史正文和快照均保留，未修改正式 REQ、任务 YAML、契约、门禁或验收状态。

|文件|已修正|来源与边界|
|---|---|---|
|`PRODUCT_ROADMAP.md`|REQ046–050 归入分布式任务协作；REQ055–060 归入 Identity/Trust，显式标明 REQ055 身份主体绑定；依真实 DAG 把 CORE-008/CAP-001基础、SIM kernel、HAL Runtime Host/Virtual Discovery、CAP自动发现分层|对应 `PRODUCT_CAPABILITIES.md` Task/Identity 能力映射与 `engineering/tasks/M1/UIM-ENG-CORE-008.yaml`、`CAP-001/002`、`SIM-001…004`、`HAL-002/003` 依赖字段；未升级候选需求或任务状态|
|`HANDOVER.md`|仅替换顶部当前摘要；记载 main b2dd37…/PR27、PR28评审入口、PR1/#6仍开放冲突和当前未授权边界|本轮实时 GitHub/Git 查询；后续历史会话交接全文保留，按历史快照处理|
|`PROJECT_STATUS.md`|更新当前 main/PR 及产品/实验/验收状态，增加正确 REQ 领域和依赖 DAG 摘要|PR27 已合并 b2dd37…；PR28开放；正式任务仍 CREATED/proposed/BLOCKED；S1–S4仍为实验，M0/M1不变|

实际 DAG 顺序：CORE-008 Provider Registry 依赖 CORE-001/003；CAP-001依赖CORE-008；SIM-001/002→SIM-003→SIM-004；HAL-002 Runtime Host依赖CORE-007和SIM-004；HAL-003 Virtual Discovery依赖CORE-008和HAL-002；CAP-002自动发现依赖CAP-001和HAL-003。Simulator kernel可独立于Provider Registry在自身门禁满足后并行，Runtime Host不能跳过CORE-007/SIM-004前置。
