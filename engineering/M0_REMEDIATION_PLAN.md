# M0 整改计划
日期：2026-11-28（Asia/Shanghai）；输入审计提交0fba732。执行模式manual_m0_only，未正式领取任务或签发租约。
审计发现被接受为整改依据，不代表M0验收通过。M0-A01至A10均列P0，A11延后到产品阶段。

## 工作包与既有任务映射
R编号是视图，不是新增研发任务；沿用24项M0 ID与既有DAG依赖。逐任务映射、交付物、前置条件、有效/提议路径、验收命令见remediation/m0_task_acceptance.yaml。

|包|既有任务|发现|需求/契约/测试|
|---|---|---|---|
|R1 规范恢复及基线|BOOT-001/002|A01/A03|15份source_manifest；80需求/TC-CAND原编号映射；CR-M0-003|
|R2 公共契约一致性|CT-001至014|A04/A05/A09|保留原requirement_refs（CT-002→MVP-REQ-004，CT-003→MVP-REQ-002）；time.schema/candidate.h；CR-M0-001；TimeBounds|
|R3 任务定义工程化|BOOT-003/004/006，关联全部M0定义|A02/A06|任务Schema保持原值；CR-M0-002；TaskDefinitions|
|R4 真实验收与门禁|TEST-001/002、CI-001|A03/A08/A09|CR-M0-004；GateChecks；G0–G11要求不移除|
|R5 MAEF/Runner验证|BOOT-005|A07/A10|真实MAEF临时副本回归；Skill/JSONL/结构化输出夹具|
|R6 框架端到端验证|BOOT-005、CI-001|A07/A09/A10|MAEF自带离线P2测试；真实UIM签名/集成/验收仍须独立环境|
|R7 正式验收|GATE-M0|A01至A10|所有P0关闭、批准基线、独立评审、可信验收引擎|

## 当前授权边界
已更新24项任务的具体交付物；现有allowed_write_paths与静态state保持不变。新路径是逐任务审批提案，不是生效授权。正式权限取任务和角色的交集。
候选Schema放engineering/candidates，原公共Schema及ABI未改。候选离线门禁独立于现有strict与CI，不签发ACCEPTED、不创建调度器；接入正式验收须CR批准。
候选门禁要求全部强制证据为PASS、绑定候选commit、文件摘要匹配及独立评审元数据；UNKNOWN/SKIPPED/BLOCKED/TIMEOUT等均阻塞。元数据不证明评审身份，正式身份与签名复用MAEF。

## 状态与证据分层
- 静态任务：Git中的ID、定义、依赖、文件范围；CREATED在当前Schema中是静态候选标签。
- 执行尝试：MAEF attempts的attempt_id、输入commit、输出、失败与重试，绝不由Agent自述完成。
- 工程状态：MAEF SQLite executions的版本CAS和状态；不直接编辑数据库。
- 租约：attempt/lease_epoch/期限/所有者，过期或旧fencing令牌拒绝，不从桥接会话presence推断执行权。
- 验收状态：候选输出→review→独立质量检查→集成证明→独立签名acceptance。FakeRunner不能变成正式completed。
- 本次手工实验：Git和JSON测试证据；没有正式执行尝试ID、租约或验收receipt。候选工具的READY_FOR_INDEPENDENT_REVIEW也不是正式通过。

## 规范恢复与替代基线
先使用本地归档和原始对话全文导出；记录搜索范围、缺失原因和来源。source_search.json补充搜索结果；已有审计记录保持有效，不重跑全部审计。
未恢复时按CR-M0-003提出RECONSTRUCTED独立版本：记录原缺失文档、重建依据、逐条差异、候选版本/摘要、独立评审和维护者审批。批准前source_manifest仍缺失，不把摘要/CONTEXT当原文。
不得由当前实现者自签正式批准，不生成冒充原文的新正文。

## 自动选取后续合法工作
按R3定义细化→R2候选边界→R4离线门禁→R5本机Runner/框架→R6离线框架回归执行。相互独立的候选实验可在前置全文缺失时运行，正式关闭任务仍需原DAG前置条件。
当仅剩原文、外部签名/审批、角色真实加载及UIM框架接入时停止并保存检查点；不能为了继续而放宽门禁。

## 2026-11-30 工程与契约增量（候选，未正式验收）

基线main fa3c403，已合S1首批组件仅为局部例外，不改变上文正式M0门禁。按用户“完善M0工程和契约”授权补14份计划已有contracts/ct-xxx.candidate.yaml，统一矩阵/审批摘要模板位于engineering/candidates/m0-contract-baseline-20261130；全部UNFROZEN/approval null。24任务有效路径、验收输入及阻塞重新逐项核对，未新增任务或批准权限。

现有只读候选证据工具补结构/错误/路径边界，未改变mandatory名单、strict、CI、正式Schema和验收权威。本轮实际证据、独立评审和下一步见engineering/reports/m0-engineering-20261130/README.md。旧报告数字和“未实现产品”属于各自历史时点；本轮不覆盖原记录或把S1局部结果折算为M0/M1通过。
