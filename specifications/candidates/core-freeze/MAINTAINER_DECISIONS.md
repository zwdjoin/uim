# 首批 Core 集中审批清单

状态：根据维护者 2026-12-03 决议更新。D1–D9 方向、D-01…D-10 推荐方案、独立评审修正以及 L-A/L-B/L-C 分层原则已确认，不在此重复请批。决议完整原文及来源摘要见 [维护者决议记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-device-core-maintainer-decision)。本清单只请求批准确切候选版本和是否启动一个具体正式批次；任何候选状态都不会自动生效。

## 一次性待确认事项

### 1. 批准首批五份规范候选的具体版本

请逐份批准或指出修改：SPEC-001 RECONSTRUCTED 重建候选；SPEC-002 v0.1 + 自动发现补充整合候选；ARCH-001 Core 首片候选；CONTRACT-001 生命周期/ABI/内存契约候选；TEST-001 CORE-001/002 测试定义候选。精确文件 SHA-256 以 PR #28 最新 Head 的审批包为准。批准不把 SPEC-001 变为 FULL_ORIGINAL，不自动改 source_manifest，不代表全部规范冻结；如批准，应明确适用范围及冻结版本。

### 2. 批准最小 C ABI 草案

确认 CONTRACT-001 中 `uim_core_t` opaque handle、版本化 allocator/config 表、固定宽度状态/错误常量、六个生命周期/查询 API、自然对齐与同目标 ABI 规则，或指明具体变更。ABI 在批准前仍为候选，不生成正式头文件。

### 3. 批准 CORE-001 任务定义及精确写集

确认 `CORE-001-TASK-CANDIDATE.md` 中目标、直接依赖闭包（REQ-001、REQ-002最小C ABI、REQ-003、REQ-078的同源Core/C ABI可替换边界局部条件，加REQ-006每实例总预算/配对释放/溢出部分；REQ-002和REQ-006部分为待批准映射）、拟议验收命令和断言、逐文件写集。需将 CR-M0-002 的逐文件路径扩权与任务授权分开完成；不得更新现有任务 YAML 的 CREATED/proposed/BLOCKED 状态，直到正式批准流程完成。CORE-002 仅为后续候选，不纳入首批授权。

### 4. 是否生效一个 CORE-001 单批执行例外

批准或拒绝 CR-M0-006 L-A 与 L-B 的本次具体应用：受控原生 Codex、隔离 Worktree、独立 Reviewer、准确输入摘要、CORE-001 依赖闭包、上列精确文件、外部构建目录、实际测试证据、7 个自然日或 PR 交付孰先的有效期及撤销条件。批准方向原则不等于这次具体批次已授权；未明确批准则不启动产品实现。不得声称 MAEF revision/lease/fencing 已存在。

L-C 不重新请求：维护者已明确要求完整 M0/M1、A01–A11、G0–G11 保持不变，局部 Core 通过不得视为 M0/M1/ACCEPTED。

## 不需重复决定的细节

生命周期状态集合、READY/FAILED 安全销毁、请求受理与查询确认、同步首片、allocator 抽象/每实例预算、逆序失败清理、有界对象池归 CORE-002、同实例外部串行、无未完成引用方可销毁、异步取消与迟到回调后置等原则均按维护者决议落入候选文本。文件中的返回码名称/具体状态拒绝规则、结构版本演进细节是需评审的实现契约细节，不是要求重新选择方向。
