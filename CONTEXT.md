> 最新迁移/恢复检查点：先读 HANDOVER.md 首节（2026-12-12）及其中报告；本文件下方快照为历史，不能覆盖实时 GitHub 与 PR32 专门批准。

# UIM 项目上下文入口

本文件是新Codex会话的简短加载入口，不是规范、正式需求基线或验收结论。先阅读根目录AGENTS.md和engineering/knowledge/README.md，再按问题读取以下文档：

1. `PRODUCT_VISION.md`：维护者确认的产品目标方向及其明确边界。
2. `PRODUCT_SCOPE.md`：已确认、候选范围与当前代码层次。
3. `PRODUCT_CAPABILITIES.md`：能力树、80项候选REQ、实验/产品/验收分层、接口和测试关系。
4. `engineering/knowledge/DOMAIN_MODEL.md`：领域对象关系、候选状态机、不变量和开放冲突。
5. `PRODUCT_ROADMAP.md`：依赖驱动的候选产品路线；不代表批次授权。
6. `engineering/knowledge/REASONING_RULES.md`：新功能推导和审批边界。
7. `engineering/knowledge/TEST_AND_ACCEPTANCE.md`：候选TC、实验测试及正式验收边界。

## 当前快照（2026-12-02）

- 仓库 `zwdjoin/uim`，origin/main为 `7fa561e0949ec0b51ad876b51f999f9fafa264bb`（PR #26）；以Git实时状态为准。
- S1–S4实验、PR #25百节点分区恢复、PR #26双桥冗余恢复已合入主线；它们不等于稳定产品层或正式M0/M1/S4验收。
- 另有本地功能分支 `feature/s4-redundant-partition-recovery` 比主线多4个提交，含未集成双桥实验成果；切换/改写前先检查并保留。
- 15份规范原文仍缺失/未批准；恢复的18份历史助手草案已在 `specifications/history/recovered-chat-drafts/` 保留SHA和来源。SPEC-001是重建候选；用户D1–D9确认只代表总体设计方向。
- registry中的80项需求为proposed；80个候选TC不可执行且NOT_RUN；M0/M1门禁未通过。MAEF adapter仍unverified。

具体任务状态和GitHub审查以 `PROJECT_STATUS.md`、`HANDOVER.md`、`engineering/recovery/product-mvp/RESUME.md`及Git为准。不得用本快照授权代码修改、正式需求更改或验收。
