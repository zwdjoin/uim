# 首批 Core 集中审批清单

状态：本清单记录的 D1–D9 方向、D-01…D-10 推荐方案、独立评审修正以及本 CORE-001 单批 L-A/L-B 已获维护者授权。适用文件、路径、时限、测试和保留门禁见 [本地批次授权](../../../engineering/recovery/product-mvp/AUTHORIZATION.json) 与 [授权历史](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-core-001-batch-authorization)。不请求重复批准已确认方向；其余全文规范、其他任务与 L-C 不因本批准自动冻结/放行。

## 本批已批准事项（范围有限）

### 1. 批准首批五份规范候选的具体版本

维护者已批准经本轮独立复核后修订的五份候选，仅作为 CORE-001 的直接实现依据。最终 SHA-256 绑定在 `AUTHORIZATION.json#core_001_batch`。SPEC-001 仍标 `RECONSTRUCTED`；批准不将历史草案伪装原件，不修改 source_manifest，也不冻结其余章节。

### 2. 批准最小 C ABI 草案

维护者已批准 CONTRACT-001 中 opaque handle、版本化 allocator/config 表、固定宽度状态/错误常量、生命周期/查询 API、自然对齐与同目标 ABI 规则在 CORE-001 中使用。实施过程中不得扩大为 Timer/HAL/Provider/网络接口；如需重大契约变更须另行决策。

### 3. 批准 CORE-001 任务定义及精确写集

维护者已批准 CORE-001 候选目标、直接闭包（REQ-001、002最小C ABI、003、078局部可替换边界，以及REQ-006每实例总预算/配对释放/溢出部分）、测试定义和九个精确产品路径的本地单批写权限。CORE-002 仅为后续候选，不纳入首批授权。正式全局 CORE-001 YAML 的 CREATED/proposed/BLOCKED 状态保持不变，不伪造任务调度状态。

### 4. 是否生效一个 CORE-001 单批执行例外

CR-M0-006 L-A/L-B 的本次具体应用已批准：受控原生 Codex、隔离 Worktree、独立 Reviewer、准确输入摘要、CORE-001 依赖闭包、九个精确文件、外部构建目录和实际测试证据。期限以批准日后不超过 7 个自然日或本批产品 PR 交付孰先；因原始消息未暴露准确时刻，登记了更早的保守截止值。维护者可随时撤销。不得伪造 MAEF revision/lease/fencing。

L-C 不重新请求：维护者已明确要求完整 M0/M1、A01–A11、G0–G11 保持不变，局部 Core 通过不得视为 M0/M1/ACCEPTED。

## 不需重复决定的细节

生命周期状态集合、READY/FAILED 安全销毁、请求受理与查询确认、同步首片、allocator 抽象/每实例预算、逆序失败清理、有界对象池归 CORE-002、同实例外部串行、无未完成引用方可销毁、异步取消与迟到回调后置等原则均按维护者决议落入候选文本。文件中的返回码名称/具体状态拒绝规则、结构版本演进细节是需评审的实现契约细节，不是要求重新选择方向。
