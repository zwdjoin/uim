# UIM 规范恢复转化与 Core 冻结准备

状态：评审材料；未批准、未冻结。基线：`b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`。本文不更改 `source_manifest.yaml`、正式规范、需求、任务、M0/M1 门禁。

## 状态语义

恢复状态描述来源证据；审批状态描述维护者决定；冻结状态描述被批准版本是否锁定。三者正交。现有 `source_manifest.yaml` 的 `FULL_ORIGINAL`/`MISSING_FULL_ORIGINAL` 与 `approved` 不足以表达“导出的历史消息已恢复、但原规范并非完整原件”。本材料建议仅在人工索引中分列如下正交状态，不是正式 schema：`archive_content_status`（NOT_FOUND / ARCHIVED_MESSAGE_VERIFIED / PARTIAL）、`version_status`（SINGLE / MULTIPLE / INTEGRATED）、`candidate_status`（NOT_PREPARED / REVIEW_READY / NEEDS_RECONSTRUCTION）、`approval_status`（PENDING / APPROVED）、`freeze_status`（NOT_FROZEN / FROZEN），并保留现有 `sha256` 与 `approved`；当前 source_manifest 没有 `source_kind` 字段，来源类别继续记在历史归档索引/本人工评审表中，不为表达状态而增设 schema。不得将状态自动写回正式清单。

独立核对确认 18/18 个归档消息正文 SHA-256 和字符数与 `SOURCE_DOCUMENT_MANIFEST.csv` 一致；这证明归档导出内容完整，不证明历史消息就是获批原始规范。SPEC-001 是显式重建。D1–D9 用户确认见 [确认记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md)。

## 15 份规范状态

`历史归档`只表示对应消息正文已找到并通过清单校验。所有行的 `原始正式规范批准` 均为 UNKNOWN/未证明；无一因此自动获批或冻结。

|规范|历史材料及版本|完整性/修订/确认|候选与批准状态|
|---|---|---|---|
|SPEC-001|`recovered-chat-drafts/UIM-SPEC-001-chat-response-RECONSTRUCTED.md` (RECONSTRUCTED)|历史原文不可得；按 D9 重建，不能称原文；以 D1–D9 为边界|本轮首批重建候选；待批准，未冻结|
|SPEC-002|`.../UIM-SPEC-002-v0-1-0-22a5f544.md` + `.../UIM-SPEC-002-auto-discovery-amendment-0210b08a.md`|正文已恢复；补充为后续修订，需按条整合；D2及独立消息确认真实设备发现方向|本轮首批整合候选；修订批准状态待维护者确认|
|SPEC-003|`UIM-SPEC-003-v0-1-0-3603390a.md`|单个归档消息完整；原始规范完整性/后续修订未知|尚未形成正式候选；待评审整理|
|SPEC-004|`UIM-SPEC-004-v0-1-0-362139d1.md`|同上|尚未形成正式候选；待评审整理|
|SPEC-005|`UIM-SPEC-005-v0-1-0-bfed328e.md`|同上|尚未形成正式候选；待评审整理|
|SPEC-006|`.../UIM-SPEC-006-v0-1-0-0cf74ea8.md` + `.../UIM-SPEC-006-v0-2-0-d0fd1146.md`|0.2 明确深化 0.1，不宜整篇覆盖；需基础概念加逐条并入路由/profile 修订|待形成版本整合候选；待批准|
|SPEC-007|`UIM-SPEC-007-v0-1-0-8ccc4795.md`|单个归档消息完整；原始规范完整性/后续修订未知|尚未形成正式候选；待评审整理|
|SPEC-008|`UIM-SPEC-008-v0-1-0-3b0c78b4.md`|同上|尚未形成正式候选；待评审整理|
|SPEC-009|`UIM-SPEC-009-v0-1-0-361d6cb1.md`|同上|尚未形成正式候选；待评审整理|
|ARCH-001|`.../UIM-ARCH-001-v0-1-0-c3facffa.md` + `.../UIM-ARCH-001-v0-2-0-1b88e95f.md`|0.2 明确承接并收敛 0.1；生命周期/调度细节仍有冲突；历史正式批准未知|本轮首批 Core 架构候选；仅限 Core 首片评审，非全篇冻结|
|ARCH-002|`.../UIM-ARCH-002-v0-1-0-6e3e0559.md`|单个归档消息完整；更后续状态未知|尚未形成正式候选；待评审整理|
|CONTRACT-001|`.../UIM-CONTRACT-001-v0-1-0-46bcd889.md`|历史助手草案正文已归档，正式原件仍缺失；destroy 对 CREATED 与 STOPPED 的规定相冲突；未见获批签署证据|本轮首批最小生命周期/内存契约候选；冲突待批准|
|TEST-001|`.../UIM-TEST-001-v0-1-0-b217953d.md`|历史测试映射已恢复；REQ006→TC-MEM-001..006，INV-001/002 已有映射；候选新增场景不得算现有覆盖|本轮首批 Core 用例候选；未执行/未验收|
|PLAN-001|`.../UIM-PLAN-001-v0-1-0-68c888b6.md`|单个归档消息完整；现行 roadmap/tasks 是否已完全吸收需交叉审阅|尚未形成正式候选；不得据历史计划改任务状态|
|DEV-001|`.../UIM-DEV-001-v0-1-0-6e562729.md`|单个归档消息完整；实现约束须与当前批准契约再核对|尚未形成正式候选；待评审整理|

省略路径前缀均为 `specifications/history/recovered-chat-drafts/`。逐文件摘要见 `../../history/recovered-chat-drafts/SOURCE_DOCUMENT_MANIFEST.csv`；历史索引 `../../history/INDEX.md`。现行 `source_manifest.yaml` 将 15/15 正式原件都标为 `MISSING_FULL_ORIGINAL`、`approved: false`；`INDEX.md` 对 ARCH-002/TEST-001/PLAN-001/DEV-001 另记 `PARTIAL_EXCERPTS`。这些状态与新核实的归档消息并不矛盾：归档的是历史助手消息，不能用归档命中改成正式原件已恢复。

## 首批 Core 待评审候选

以下候选保存在同目录独立文件，明确不修改正式规范路径：

- [SPEC-001 候选](SPEC-001-candidate.md)：标注为按 D9 重建。
- [SPEC-002 候选](SPEC-002-candidate.md)：原 v0.1 + 自动发现补充的逐项整合。
- [ARCH-001 Core 首片候选](ARCH-001-core-slice-candidate.md)：限定隔离、C11 边界、HAL 可移植原则。
- [CONTRACT-001 生命周期与内存候选](CONTRACT-001-lifecycle-candidate.md)：集中待决冲突与替代方案。
- [TEST-001 首批验收候选](TEST-001-core-candidate.md)：复用历史映射并列出待批准场景。
- [集中审批清单](MAINTAINER_DECISIONS.md)：按 2026-12-03 决议仅列需维护者批准的确切规范、ABI、任务与单批授权；D-01…D-10 不重复请批。
- [CORE-001 任务定义候选](CORE-001-TASK-CANDIDATE.md)：直接依赖、CR-M0-002逐文件路径授权候选、精确写集、计划命令、断言与停止条件。
- [CORE-002 后续任务候选](CORE-002-FOLLOWUP-TASK-CANDIDATE.md)：池容量与预算后续范围，不属于本批授权。
- [CR-M0-006 CORE-001 补充候选](CR-M0-006-CORE-001-ADDENDUM-CANDIDATE.md)：保存旧授权绑定的 CR 原件，另列本批待批 L-A/L-B/L-C 应用。
- [M0 开工条件评估](M0_START_READINESS.md)：按 A–E 分类现有门禁、CR-M0-006 状态及最小解阻路径。

内容是便于评审的最小决策草稿，不是已经完成、批准或冻结的完整 15 份规范。

## 已确认方向与本轮审批边界

维护者 2026-12-03 已确认 D-01…D-10 技术方向及独立评审修正：一次性生命周期、同步首片但请求受理与状态完成分开、create/init 分离、每实例版本化 Allocator、失败逆序清理、有界对象池归 CORE-002、同实例外部串行、READY/安全 FAILED 可销毁、无未完成引用才释放、首批不做异步取消/迟到回调代次。该方向决议不冻结本轮文件中的具体状态码、ABI 结构和逐条规范版本；准确需批准项见 [集中审批清单](MAINTAINER_DECISIONS.md)。

## M0 解阻路径

维护者已确认技术方向及 D-01…D-10，不再重复请批。本轮只请求批准五份候选的准确修订版本/摘要、最小 ABI、CORE-001 任务/逐文件写集及 CR-M0-006 L-A/L-B 对该批的具体应用；完整 L-C 不变。SPEC-001 仍须以 `RECONSTRUCTED` 标记并经独立评审/维护者批准，不能写成 `FULL_ORIGINAL`。当前 `tools/bootstrap/validate.py` 来源分类和固定 `--strict` exit 2 仍按原流程；本 PR 不改 source_manifest、门禁或正式任务。CORE-001 精确候选写集已列于 task draft，实际写权限仍须 CR-M0-002 逐文件批准。其余十份规范依原范围继续评审，不是首批依赖，也未被删除/关闭。

## 独立复核

两名独立 Agent 均在不编辑候选的情况下复核了来源/版本、D1–D9 边界、SPEC-002 四维能力状态、历史 REQ↔TC 映射、生命周期异步语义、M0/写路径边界。Agent A 确认 18/18 摘要和字符数匹配，并指出修复了源文件名及 `source_kind` 字段误述；最终结论 PASS，可进入维护者评审。Agent B 重算 18/18 摘要/Unicode 字符数，指出并修复 D1–D9 遗漏、REQ-001/003/006/078 测试链、真实板级虚实复用证据边界及 CR-M0-003/strict 区别；最终结论 PASS，可作为未批准候选送审。独立 Agent 仅做评审，没有批准任何规范或 M0 状态。

## 现有需求/任务/测试追溯

CORE-001 正式任务仍引用 MVP-REQ-001、003、078 与 TC-CAND-001、003、078；CORE-002 引用 MVP-REQ-006 与 TC-CAND-006。两项正式任务仍为 CREATED/proposed/BLOCKED_PENDING_DEFINITION，CORE-001 正式写路径仍仅 `core/runtime/**`。本轮新增独立任务定义候选和精确拟议写集，不改正式任务/需求/TC；历史映射另有 REQ-001→TC-ARCH-001、REQ-003→TC-CORE-001..004、REQ-006→TC-MEM-001..006、REQ-078→TC-ARCH-003（TEST-001 历史正文 §7.1/§7.5）。当前 task 改用 TC-CAND-001/003/006/078；这是静态追溯链，不证明 executable assertion。S1 实验只佐证原型方向；未作为正式产品验收证据。

## 2026-12-03 本轮增量独立评审

独立 Agent 对本轮路线图和任务 DAG 只读复核为 **PASS**：REQ046–050归入Task/Collaboration，REQ055身份主体绑定；REQ010归CAP-004，REQ064归HAL-001；CAP-003无正式`requirement_refs`，路线图不臆造映射并明确环境/资源前置；Network及REQ069基础存储位于依赖GATE-M3的M4 Task之前；REQ058/060标为后续Task安全约束；REQ005异步不并入CORE-001，REQ002仅列候选直接映射。Provider Registry、SIM kernel、Runtime Host、Virtual Discovery及自动发现顺序逐项核对了现有YAML依赖。CORE-001九条CR-M0-002路径与CR-M0-006附录一致，正式任务、门禁和需求文件未改；两份CR均保持待批准。HANDOVER及PROJECT_STATUS的历史正文保留。测试 target 尚不存在，测试未执行/未通过；只进行了文档、结构与ABI声明语法检查。
