# ChatGPT ↔ Codex 设计变更同步协议（候选）
Git中的批准基线是唯一正式输入；聊天输出是提案，不自动覆盖规范。每个变更创建CR，包含当前commit、规范版本及条款、旧/新内容、理由、需求/ABI/Schema/测试/任务影响、迁移与回滚、审批证据。
状态：PROPOSED → IMPACT_REVIEW → APPROVAL_REQUIRED → APPROVED → IMPLEMENTING → VERIFIED → INTEGRATED；拒绝则REJECTED。维护者批准重大需求、安全、ABI、门禁或权限变更。新版本独立保存，旧版本不可静默覆盖。Codex只调度已批准且依赖满足的任务；更新受影响任务的证据有效性。集成候选必须与实际目标提交一致。
Codex回传：commit、变更摘要、真实测试报告、失败复现、决策及阻塞。ChatGPT讨论时先读取对应版本，不能以旧聊天推断现状。无连接时由用户传递文件。不得同步密钥或无关私人资料。
CR模板：engineering/change_requests/TEMPLATE.yaml。此协议不实现MAEF状态机。

## 本轮双向交接
ChatGPT负责需求/架构/规范/CR及独立评审；Codex负责实现/测试/修复及授权执行，本轮另授权交接文档整理；MAEF独立维护协调与工程状态。当前交接检查点HANDOVER.md，来源与SPEC-002入口见engineering/handover/。确认总体方向不等于批准全文/CR或冻结契约。读取时指定交接分支及准确提交，核对文件摘要与历史报告时点。
