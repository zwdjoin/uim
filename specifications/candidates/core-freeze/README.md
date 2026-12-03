# UIM 规范恢复转化与 Core 冻结准备

状态：PR #28 中的 CORE-001 直接依赖候选已按维护者本轮授权修订，批准范围仅限 CORE-001 单批实施；不等于其余规范整体冻结。正式 source_manifest、需求、全局任务状态及 M0/M1 门禁保持不变。审批来源、候选摘要和边界见 `engineering/recovery/product-mvp/AUTHORIZATION.json#core_001_batch`。

## 状态语义

恢复状态描述来源证据；审批状态描述维护者决定；冻结状态描述被批准版本是否锁定。三者正交。现有 `source_manifest.yaml` 的 `FULL_ORIGINAL`/`MISSING_FULL_ORIGINAL` 与 `approved` 不足以表达“导出的历史消息已恢复、但原规范并非完整原件”。本材料建议仅在人工索引中分列如下正交状态，不是正式 schema：`archive_content_status`（NOT_FOUND / ARCHIVED_MESSAGE_VERIFIED / PARTIAL）、`version_status`（SINGLE / MULTIPLE / INTEGRATED）、`candidate_status`（NOT_PREPARED / REVIEW_READY / NEEDS_RECONSTRUCTION）、`approval_status`（PENDING / APPROVED）、`freeze_status`（NOT_FROZEN / FROZEN），并保留现有 `sha256` 与 `approved`；当前 source_manifest 没有 `source_kind` 字段，来源类别继续记在历史归档索引/本人工评审表中，不为表达状态而增设 schema。不得将状态自动写回正式清单。

独立核对确认 18/18 个归档消息正文 SHA-256 和字符数与 `SOURCE_DOCUMENT_MANIFEST.csv` 一致；这证明归档导出内容完整，不证明历史消息就是获批原始规范。SPEC-001 是显式重建。D1–D9 用户确认见 [确认记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md)。

## 15 份规范状态

`历史归档`只表示对应消息正文已找到并通过清单校验。所有行的 `原始正式规范批准` 均为 UNKNOWN/未证明；无一因此自动获批或冻结。

|规范|历史材料及版本|完整性/修订/确认|候选与批准状态|
|---|---|---|---|
|SPEC-001|`recovered-chat-drafts/UIM-SPEC-001-chat-response-RECONSTRUCTED.md` (RECONSTRUCTED)|历史原文不可得；按 D9 重建，不能称原文；以 D1–D9 为边界|本修订版获批作为 CORE-001 直接依赖；完整 SPEC-001 未冻结|
|SPEC-002|`.../UIM-SPEC-002-v0-1-0-22a5f544.md` + `.../UIM-SPEC-002-auto-discovery-amendment-0210b08a.md`|正文已恢复；按条整合自动发现补充；D2确认真实设备发现方向|本修订版获批用于 CORE-001 所需语义；完整 SPEC-002 未整体冻结|
|SPEC-003|`UIM-SPEC-003-v0-1-0-3603390a.md`|单个归档消息完整；原始规范完整性/后续修订未知|尚未形成正式候选；待评审整理|
|SPEC-004|`UIM-SPEC-004-v0-1-0-362139d1.md`|同上|尚未形成正式候选；待评审整理|
|SPEC-005|`UIM-SPEC-005-v0-1-0-bfed328e.md`|同上|尚未形成正式候选；待评审整理|
|SPEC-006|`.../UIM-SPEC-006-v0-1-0-0cf74ea8.md` + `.../UIM-SPEC-006-v0-2-0-d0fd1146.md`|0.2 明确深化 0.1，不宜整篇覆盖；需基础概念加逐条并入路由/profile 修订|待形成版本整合候选；待批准|
|SPEC-007|`UIM-SPEC-007-v0-1-0-8ccc4795.md`|单个归档消息完整；原始规范完整性/后续修订未知|尚未形成正式候选；待评审整理|
|SPEC-008|`UIM-SPEC-008-v0-1-0-3b0c78b4.md`|同上|尚未形成正式候选；待评审整理|
|SPEC-009|`UIM-SPEC-009-v0-1-0-361d6cb1.md`|同上|尚未形成正式候选；待评审整理|
|ARCH-001|`.../UIM-ARCH-001-v0-1-0-c3facffa.md` + `.../UIM-ARCH-001-v0-2-0-1b88e95f.md`|0.2 明确承接并收敛 0.1；生命周期/调度细节仍有冲突；历史正式批准未知|本修订首片边界获批用于 CORE-001；非全篇冻结|
|ARCH-002|`.../UIM-ARCH-002-v0-1-0-6e3e0559.md`|单个归档消息完整；更后续状态未知|尚未形成正式候选；待评审整理|
|CONTRACT-001|`.../UIM-CONTRACT-001-v0-1-0-46bcd889.md`|历史助手草案正文已归档，正式原件仍缺失；历史 destroy 对 CREATED 与 STOPPED 的规定相冲突|本修订契约获批作 CORE-001 单批实现依据；不构成全项目 ABI 冻结|
|TEST-001|`.../UIM-TEST-001-v0-1-0-b217953d.md`|历史测试映射已恢复；REQ006→TC-MEM-001..006，INV-001/002 已有映射；新增场景仍不等于完整正式 TC 覆盖|C1–C7 设计获批为 CORE-001 批次验收定义；测试代码未实现、NOT_RUN|
|PLAN-001|`.../UIM-PLAN-001-v0-1-0-68c888b6.md`|单个归档消息完整；现行 roadmap/tasks 是否已完全吸收需交叉审阅|尚未形成正式候选；不得据历史计划改任务状态|
|DEV-001|`.../UIM-DEV-001-v0-1-0-6e562729.md`|单个归档消息完整；实现约束须与当前批准契约再核对|尚未形成正式候选；待评审整理|

省略路径前缀均为 `specifications/history/recovered-chat-drafts/`。逐文件摘要见 `../../history/recovered-chat-drafts/SOURCE_DOCUMENT_MANIFEST.csv`；历史索引 `../../history/INDEX.md`。现行 `source_manifest.yaml` 将 15/15 正式原件都标为 `MISSING_FULL_ORIGINAL`、`approved: false`；`INDEX.md` 对 ARCH-002/TEST-001/PLAN-001/DEV-001 另记 `PARTIAL_EXCERPTS`。这些状态与新核实的归档消息并不矛盾：归档的是历史助手消息，不能用归档命中改成正式原件已恢复。

## 首批 Core 待评审候选

以下候选保存在同目录独立文件，明确不修改正式规范路径：

- [SPEC-001 候选](SPEC-001-candidate.md)：标注为按 D9 重建。
- [SPEC-002 候选](SPEC-002-candidate.md)：原 v0.1 + 自动发现补充的逐项整合。
- [ARCH-001 Core 首片候选](ARCH-001-core-slice-candidate.md)：限定隔离、C11 边界、HAL 可移植原则。
- [CONTRACT-001 生命周期与内存候选](CONTRACT-001-lifecycle-candidate.md)：集中首批状态/错误码、输出槽、预算和所有权契约。
- [TEST-001 首批验收定义](TEST-001-core-candidate.md)：复用历史映射并列出已获批的 C1–C7 批次场景；测试代码和运行结果另行留证。
- [集中审批清单](MAINTAINER_DECISIONS.md)：按 2026-12-03 决议记录已批准的单批范围及仍需维护者决定的事项；D-01…D-10 不重复请批。
- [CORE-001 任务定义](CORE-001-TASK-CANDIDATE.md)：获批单批依赖、精确九文件写集、计划命令、断言与失败处理。
- [CORE-002 后续任务候选](CORE-002-FOLLOWUP-TASK-CANDIDATE.md)：池容量与预算后续范围，不属于本批授权。
- [CR-M0-006 CORE-001 单批补充](CR-M0-006-CORE-001-ADDENDUM-CANDIDATE.md)：保留旧授权来源，登记本批已批准的 L-A/L-B 局部例外；L-C 不变。
- [M0 开工条件评估](M0_START_READINESS.md)：按 A–E 分类现有门禁、CR-M0-006 状态及最小解阻路径。

内容是便于评审的最小决策草稿，不是已经完成、批准或冻结的完整 15 份规范。

## 已确认方向与本轮审批边界

维护者 2026-12-03 已确认 D-01…D-10 技术方向及独立评审修正，并通过本轮授权批准以下五份候选在 CORE-001 直接依赖闭包内使用：SPEC-001（保持 RECONSTRUCTED，未标成原始全文）、SPEC-002（自动发现及操作分类语义）、ARCH-001 Core 首片、CONTRACT-001 本候选 ABI/状态/Allocator 契约、TEST-001 C1–C7 测试定义。批准只用于 CORE-001 单批；不冻结其他章节、不改变 source_manifest。精确摘要绑定于授权记录。D-01…D-10 不重复请求批准。

## M0 解阻路径

维护者已批准 CORE-001 的直接依赖闭包、候选接口/测试定义、九个产品路径的本地单批例外及 CR-M0-006 L-A/L-B 应用；本轮执行权限以授权记录中的当前 PR#28 基线及最终修订摘要为准。正式 CORE-001 全局 YAML 仍 CREATED/proposed/BLOCKED，CR-M0-002/006 历史文件的其他任务范围不变。SPEC-001 保留 `RECONSTRUCTED` 分类；未更改 source_manifest。`tools/bootstrap/validate.py --strict` 仍 exit 2；完整 M0/M1、A01–A11、G0–G11及 L-C 完整门禁保持原状态。其余十份规范仍需后续评审，不纳入此单批。

## 独立复核

规范恢复阶段的历史独立复核只适用于其当时 Head，不能替代当前版本评审。本轮 CORE-001 候选专项独立复核结论与整改见下方“2026-12-03 CORE-001 批次契约复核”。维护者授权记录只改变单批适用范围，不自动改变来源状态或完整 M0/M1。

## 现有需求/任务/测试追溯

CORE-001 正式任务仍引用 MVP-REQ-001、003、078 与 TC-CAND-001、003、078；CORE-002 引用 MVP-REQ-006 与 TC-CAND-006。两项正式任务仍为 CREATED/proposed/BLOCKED_PENDING_DEFINITION，CORE-001 正式写路径仍仅 `core/runtime/**`。本轮新增独立任务定义候选和精确拟议写集，不改正式任务/需求/TC；历史映射另有 REQ-001→TC-ARCH-001、REQ-003→TC-CORE-001..004、REQ-006→TC-MEM-001..006、REQ-078→TC-ARCH-003（TEST-001 历史正文 §7.1/§7.5）。当前 task 改用 TC-CAND-001/003/006/078；这是静态追溯链，不证明 executable assertion。S1 实验只佐证原型方向；未作为正式产品验收证据。

## 2026-12-03 本轮增量独立评审

独立 Agent 对本轮路线图和任务 DAG 只读复核为 **PASS**：REQ046–050归入Task/Collaboration，REQ055身份主体绑定；REQ010归CAP-004，REQ064归HAL-001；CAP-003无正式`requirement_refs`，路线图不臆造映射并明确环境/资源前置；Network及REQ069基础存储位于依赖GATE-M3的M4 Task之前；REQ058/060标为后续Task安全约束；REQ005异步不并入CORE-001，REQ002仅列候选直接映射。Provider Registry、SIM kernel、Runtime Host、Virtual Discovery及自动发现顺序逐项核对了现有YAML依赖。CORE-001 九条本地路径授权与 CR 附录一致；正式全局任务、需求与门禁 YAML 未改。PR #28 候选分支上的本轮改动状态见最新批次契约复核记录。测试 target 仍需本批实现后实际构建运行。


## M1 阶段首批集中审批入口（2026-12-03）

以上保留CORE001规范准备/评审时点资料，其中“测试不存在/NOT_RUN”仅描述当时；PR29已合并的当前产品事实以本节、PRODUCT_CAPABILITIES及PROJECT_STATUS为准。CORE002与三组后续测试仍为未实现计划，不沿用CORE001结果。

维护者已批准阶段 L-A、指定知识/Skill维护、产品Core sanitizer CI及条件满足的低风险PR合并，授权原文及期限见 [授权登记](../../../engineering/recovery/product-mvp/AUTHORIZATION.json) 的 `m1_stage`；原 CORE001 单批授权已结束。本节材料入库/PR合并不构成下列候选契约批准。

当前只需一次批准 [CORE-002首批内存契约与八路径](CORE-002-FOLLOWUP-TASK-CANDIDATE.md) §2–8，含CORE001测试补强。无需重批阶段执行方式；具体产品实现、test_memory代码及目标当前尚不存在，NOT_RUN。现有公共ABI不修改，DAG及完整M0/M1门禁保留。

[Runtime、Simulator、Provider/HAL三组近期候选](M1-CONTRACT-GROUPS-CANDIDATE.md) 为滚动设计材料；关键时间/DES、异步完成与Provider所有权需在各自实施前成组批准，不阻塞首批无此依赖的内存组件。

独立评审及本次CI真实执行证据见 [verification.json](../../../engineering/reports/product-mvp/m1-stage/verification.json)；远程CI绑定本轮PR准确Head。新增产品能力目前仍是已合并CORE001；本轮CI/知识维护不计入六个产品PR额度。
