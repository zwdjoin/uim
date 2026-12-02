# UIM 产品知识体系入口

本目录是 Codex 的产品知识导航与推理规则。它不取代 specifications、registry、正式任务、用户授权、M0/M1 门禁或验收系统。所有知识均按来源分类，不能把完整的助手草案误当作批准规范。

## 新会话加载顺序

1. 阅读根目录 AGENTS.md 与本文件，遵循工程规则。
2. 阅读 CONTEXT.md，取得项目快照及加载路径。
3. 解释产品目标或规划功能时，阅读根目录 PRODUCT_VISION.md、PRODUCT_SCOPE.md、PRODUCT_CAPABILITIES.md、PRODUCT_ROADMAP.md，以及本目录 DOMAIN_MODEL.md。
4. 需要追踪需求与测试时，使用 registry/requirements.yaml、engineering/traceability/source_traceability.csv、engineering/traceability/matrix.csv、tests/ 与 M0_AUDIT_REPORT.json；这些候选映射不构成批准。
5. 设计接口、状态机或仿真机制时，先查 specifications/history/INDEX.md 和 engineering/source_manifest.yaml，再按需要打开本知识库的历史恢复索引与对应原文。
6. 判断实际完成度时，以当前 Git 主线代码、可运行测试与 CI 证据为准，阅读 PROJECT_STATUS.md 和最新交接。实验代码必须标为实验，不等同于产品集成。
7. 涉及门禁、任务授权、MAEF执行凭据时，读取工程现有授权/恢复文件并遵循项目规则；不得从本知识文档推导权限。
8. 独立验证知识能否支持新会话推理时，按 INDEPENDENT_KNOWLEDGE_TEST.md 执行并将逐题证据与结论存入 engineering/reports/product-knowledge/；未由独立会话完成的验证不得标成通过。

## 来源优先级与状态

- 用户明确确认的原始消息：仅在被明确确认的设计方向内有效。本次确认记录位于 history/UIM-historical-decisions-and-user-confirmations.md。D1–D9 不等于完整SPEC-001、80项需求、量化验收条件或M0通过。
- 正式批准且冻结的原规范/契约：若可获得，约束其明示范围。目前 source_manifest.yaml 所列15份文件都未达到完整原文且已批准状态；4份只有片段。
- 当前代码、测试输出和CI：只证明具体提交与运行路径上的实现事实，不决定需求含义或正式验收。
- registry、CONTEXT、engineering/decisions/context_decisions.yaml：迁移索引或候选，须保持其 proposed 状态。
- recovered-chat-drafts 下的材料：历史助手草案/修订/重建候选，仅作设计上下文。逐份来源、消息ID、UTC时间、版本、类型和SHA见该目录 SOURCE_DOCUMENT_MANIFEST.csv。SPEC-001 明确是重建候选；SPEC-002自动发现补充不是已冻结V0.2。
- 助手在历史对话中的“确认”、设计表、测试名、已有候选任务均不能代替用户批准。

冲突、不确定来源或缺失规范必须显式列为 OPEN/UNKNOWN；不得静默选边，不得改 source_manifest、冻结ABI/Schema、正式任务状态或门禁来使记录看似完整。

## 功能推理格式

任何从总体目标新推导的功能必须写明：类别（已批准方向/待评审候选/技术建议/未确认假设）、来源与定位、推导理由、解决的问题、现有功能关系、接口/数据、异常边界、安全和资源影响、测试与验收、依赖/风险、是否需维护者批准。没有正式来源的条目不得加入 registry 正式需求。

## 当前事实快照

- Git基线：origin/main `7fa561e0949ec0b51ad876b51f999f9fafa264bb`（PR #26）；对应于2026-12-02审计。
- S1–S4和PR #25/#26相关成果主要是experiments下的可复现实验；不能据此宣称完整产品栈或正式M0/M1/S4验收。
- 80项 registry 条目均为 proposed；候选TC不可执行/未运行；正式规范与验收门禁维持原状。
- 当前功能分支 `feature/s4-redundant-partition-recovery` 在独立 worktree 有4个未进入origin/main的提交；该工作与产品知识文档分支分开保留。具体状态以Git和HANDOVER为准。

