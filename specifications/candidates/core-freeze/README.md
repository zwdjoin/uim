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
- [维护者决策清单](MAINTAINER_DECISIONS.md)：集中列出生命周期、Allocator、并发及异步边界的待决选择。
- [M0 开工条件评估](M0_START_READINESS.md)：按 A–E 分类现有门禁、CR-M0-006 状态及最小解阻路径。

内容是便于评审的最小决策草稿，不是已经完成、批准或冻结的完整 15 份规范。

## 集中决策

1. `destroy(CREATED)`：方案 A 接受从 CREATED 直接 destroy；方案 B 强制 stop 后 destroy。建议 A，destroy 幂等仅能通过仍有效的受控句柄表述，不能解引用已释放裸指针验证二次 destroy。
2. 对象分配：方案 A 固定 caller-owned arena；方案 B 创建时注入 allocator；方案 C 二者之一作为必选、另一项由 profile 提供。建议保留历史 §18 的版本化 per-instance allocator 表作为 ABI；第一批可由 caller-owned 固定 arena 支撑其实现，便于容量/失败测试，不将 arena 布局写入 ABI。候选源 S1 只证明实验使用调用方存储，不足以证明 ABI 已批准。
3. 对象池：固定容量、N+1 明确失败、释放后可复用；池账本及销毁回收属于本体契约。
4. 所有权：逐字段注明借用/复制/转移；只有 Core 通过的 allocator/arena 可释放其拥有块，调用方存储仍归调用方。
5. 异步：CORE-001/002 不承诺取消/等待屏障。CORE-006/HAL 契约需决定 BUSY 返回或有界完成屏障；屏障前禁止释放被引用资源。旧完成隔离依赖 CORE-003/006，不前移伪装为当前覆盖。
6. 错误码/状态：先批准语义表和转换表，再定 ABI 数值；拒绝从 S1 实现推定正式错误码。
7. 并发：同一实例单写者或外部串行作为候选；实例间隔离可先验收，真正并行保证待决。
8. SPEC-002：明确 profile/configured、discovered、reported、available、active 的不同含义；能力上报必须说明来源、版本/状态和错误，不允许从发现/扫描中推断 available。D2 已确认真实能力须由设备自动发现并报告；待定项仅为硬件 profile 的具体本地 discovery 机制及边界，不重开该产品方向。
9. 首批评审通过不解除全局 M0：source approval、契约冲突、正式 task definitions、executable acceptance、MAEF runner/framework E2E 和 G0–G11 等现行门禁仍依策略逐项满足。

## M0 解阻路径

先由维护者批准上述首批候选的来源边界及 1–8 决策，再由独立评审修订候选；CR-M0-003 要求原始全文优先；若批准 D9 重建替代，必须独立评审、维护者批准并记录差异，且不能标为 `FULL_ORIGINAL`。`tools/bootstrap/validate.py:28` 的来源筛选仅将 `FULL_ORIGINAL`、已批准且摘要匹配者视为满足来源项；这是来源分类限制。独立地，`:32` 使当前 `--strict` 无论来源是否合格都退出 2，直至正式验收政策实现。重建替代如何满足来源门禁须先由维护者按现有 CR/门禁明确处理，不得伪造状态。候选工具成功至多是 `READY_FOR_INDEPENDENT_REVIEW`（`engineering/remediation/gate_policy.yaml`）；M0 正式验收需独立证据，修改正式清单或登记候选另走授权。候选任务写路径仅 `core/runtime/**`，不含公共 include、tests 或构建入口；需按正式 CT/CORE 任务授权扩展后才能实施接口和测试。其余 10 份待评审规范分三组：SPEC-003/004/ARCH-002（唯一能源账本与能源等级、坐标/ground-truth、same-time delta）；SPEC-005/006/007/008（消息 ACK/超时、路由 Profile 版本整合、任务副作用/授权、安全密钥与离线撤销）；SPEC-009/PLAN-001/DEV-001（DES 检查点/回放与 100 Core 场景条件、历史计划与当前 DAG、调度 lease/fencing 和 MAEF 独立边界）。这些待决问题对照 `engineering/CONTEXT_OPEN_ISSUES.md` 及各历史草案，分批独立评审；不阻止首批 Core 候选收敛，也不豁免当前全局门禁。CR-M0-001…005 当前 approval 未决，继续按原门禁处理。

## 独立复核

两名独立 Agent 均在不编辑候选的情况下复核了来源/版本、D1–D9 边界、SPEC-002 四维能力状态、历史 REQ↔TC 映射、生命周期异步语义、M0/写路径边界。Agent A 确认 18/18 摘要和字符数匹配，并指出修复了源文件名及 `source_kind` 字段误述；最终结论 PASS，可进入维护者评审。Agent B 重算 18/18 摘要/Unicode 字符数，指出并修复 D1–D9 遗漏、REQ-001/003/006/078 测试链、真实板级虚实复用证据边界及 CR-M0-003/strict 区别；最终结论 PASS，可作为未批准候选送审。独立 Agent 仅做评审，没有批准任何规范或 M0 状态。

## 现有需求/任务/测试追溯

CORE-001 当前正式候选任务引用 MVP-REQ-001、003、078 与 TC-CAND-001、003、078；CORE-002 引用 MVP-REQ-006 与 TC-CAND-006。任务仍为 CREATED、definition_status=proposed、acceptance_status=BLOCKED_PENDING_DEFINITION，写路径仅 `core/runtime/**`。本候选只提出场景细化，不改任务/需求/TC；历史映射另有 REQ-001→TC-ARCH-001、REQ-003→TC-CORE-001..004、REQ-006→TC-MEM-001..006、REQ-078→TC-ARCH-003（TEST-001 历史正文 §7.1/§7.5）。当前 task 改用 TC-CAND-001/003/006/078；这是静态追溯链，不证明 executable assertion。S1 实验只佐证原型方向；未作为正式产品验收证据。
