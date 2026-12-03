# CR-M0-006 CORE-001 单批补充候选

状态：`APPROVAL_REQUIRED`，仅为现有 CR-M0-006 的候选修订材料，不构成执行授权。现有 `engineering/recovery/product-mvp/CR-M0-006.source.yaml` 的 SHA-256 `4b1c741e72e88ec17ec4c90e65adce88aa3bbe21537ac95e9523f42101533bcb` 被既有 Skill 同步授权 JSON 固定；为保护历史证据，本轮不改写原件。维护者批准本补充后，应在正式机制下生成/登记下一份 CR 修订并保留该历史快照。

## 输入与依赖

- 最新 UIM `origin/main`: `b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`。
- PR #28 当前本轮起始 Head：`cf0c37cb5c842943b07da7709a3452019739a8f2`；本补充须与 PR 最终 Head、文件摘要一起批准。
- 维护者决议：`engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-device-core-maintainer-decision`。
- 批次：`UIM-ENG-CORE-001` 单独一批；CORE-002 不纳入授权。
- 直接依赖候选：MVP-REQ-001、002、003；REQ-078 仅同一 Core 源/C ABI 可替换边界局部条件；REQ-006 仅每实例总预算、配对释放、溢出安全。REQ-002仅为现有公共C ABI需求在本批的候选任务映射；REQ-004时间语义与REQ-005异步运行时排除在首片外，按后续适用任务处理。依赖闭包由维护者确认，不修改正式需求映射或状态。

## L-A 执行方式候选

受控原生 Codex 单批执行；主 Agent 协调/集成，必要时用子 Agent 分工；独立 Reviewer 与实现者分离。使用新隔离 Worktree、准确输入 commit/哈希、独立外部构建目录、逐文件写集及测试证据。建议有效期为批准时刻起 7 个自然日或本批 PR 交付孰先；批准时记录绝对起止时间、授权来源和撤销渠道。发生审批撤销/过期、输入摘要改变、超范围写入、依赖冲突、生命周期清理不安全、测试失败或 Reviewer 阻断时立即停止并保留检查点。不伪造 MAEF revision、lease、fencing token 或正式验收状态。

## L-B 本批直接闭包

仅需要经批准的 SPEC-001 重建边界、SPEC-002 对首片无冲突的模型语义、ARCH-001 Core/C ABI 边界、CONTRACT-001 生命周期/Allocator 契约、TEST-001 CORE-001 断言计划和 CORE-001 任务定义。暂不依赖或实现完整 Provider/HAL API、Provider Registry、Virtual HAL/Simulator、网络、任务、安全服务、异步取消、CORE-003 代次回调、CORE-006 运行时或对象池 N+1。

遗漏的需求/规范继续保留并处于原状态；L-B 不等于删除、完成或全局解冻。

## L-C 不变

完整 M0/M1、A01–A11、G0–G11、strict exit 2 与现有正式验收规则保持不变。单批测试通过只表示本批交付证据，不表示 M0/M1/ACCEPTED。

## 精确候选 Git 写路径

需先按 CR-M0-002 逐文件授权；下列清单不生效至批准：

- `include/uim/core.h`
- `core/CMakeLists.txt`
- `core/runtime/device.c`
- `core/runtime/device_internal.h`
- `CMakeLists.txt`
- `tests/core/CMakeLists.txt`
- `tests/core/test_device_lifecycle.c`
- `tests/core/test_abi_c.c`
- `tests/core/test_abi_cpp.cpp`

外部构建目录另由授权记录指定，不复用其他 Worktree/构建目录。任何新增 Git 路径须停下另行批准。

## 验收与状态

测试目标、计划命令、断言与证据字段见 [TEST-001 候选](TEST-001-core-candidate.md) 与 [CORE-001 任务定义候选](CORE-001-TASK-CANDIDATE.md)。这些 target 当前尚不存在；测试需在批准批次中先实现 harness，后实现 Core，再在确切产品提交上实际运行。当前测试状态为未实现、不可执行、NOT_RUN；不能作为通过或正式验收证据。

**请求状态：尚待维护者批准；本补充不生效。**
