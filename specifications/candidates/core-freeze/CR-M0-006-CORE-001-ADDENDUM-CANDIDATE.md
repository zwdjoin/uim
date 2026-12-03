# CR-M0-006 CORE-001 单批补充候选

状态：维护者已通过本轮明确指令批准 CORE-001 的 L-A/L-B 单批应用；本文件登记其范围，完整 L-C 不变。历史 `engineering/recovery/product-mvp/CR-M0-006.source.yaml` 的 SHA-256 `4b1c741e72e88ec17ec4c90e65adce88aa3bbe21537ac95e9523f42101533bcb` 及先前授权记录保留，不覆盖既有 S4/其他批次事实。本批批准来源、摘要、期限及撤销条件见 `AUTHORIZATION.json#core_001_batch`，不伪造 MAEF revision、lease 或 fencing。

## 输入与依赖

- 最新 UIM `origin/main`: `b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`。
- PR #28 本次授权基准 Head：`638170be46866f869ed056b1a12fa7f8bcf657ef`；本轮契约增量经复核后记录新 Head 与候选 SHA，维护者本轮授权覆盖这些明确的普通修正。
- 维护者决议：`engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-device-core-maintainer-decision`。
- 批次：`UIM-ENG-CORE-001` 单独一批；CORE-002 不纳入授权。
- 直接依赖候选：MVP-REQ-001、002、003；REQ-078 仅同一 Core 源/C ABI 可替换边界局部条件；REQ-006 仅每实例总预算、配对释放、溢出安全。REQ-002仅为现有公共C ABI需求在本批的候选任务映射；REQ-004时间语义与REQ-005异步运行时排除在首片外，按后续适用任务处理。依赖闭包由维护者确认，不修改正式需求映射或状态。

## L-A 执行方式候选

受控原生 Codex 单批执行；主 Agent 协调/集成，按风险使用 Agent 协作；独立 Reviewer 与实现者分离。使用隔离 Worktree、准确输入 commit/摘要、独立外部构建目录、九个精确写路径及实际测试证据。维护者本轮明确授权该 L-A/L-B 例外。有效期不超过批准日起 7 个自然日或本批产品 PR 交付孰先；精确对话批准时刻不可读取，记为 UNKNOWN，并采取 `2026-12-10T00:00:00Z` 保守截止上限，不自动延期。维护者可随时撤销。测试失败或普通评审阻断时保存证据、定位、修复及复测；只有撤销/到期、超范围、重大契约变化、资源不能安全清理或其他无法在当前授权内解决的问题才停止整批。不伪造 MAEF revision、lease、fencing 或正式验收。

## L-B 本批直接闭包

仅需要经批准的 SPEC-001 重建边界、SPEC-002 对首片无冲突的模型语义、ARCH-001 Core/C ABI 边界、CONTRACT-001 生命周期/Allocator 契约、TEST-001 CORE-001 断言计划和 CORE-001 任务定义。暂不依赖或实现完整 Provider/HAL API、Provider Registry、Virtual HAL/Simulator、网络、任务、安全服务、异步取消、CORE-003 代次回调、CORE-006 运行时或对象池 N+1。

遗漏的需求/规范继续保留并处于原状态；L-B 不等于删除、完成或全局解冻。

## L-C 不变

完整 M0/M1、A01–A11、G0–G11、strict exit 2 与现有正式验收规则保持不变。单批测试通过只表示本批交付证据，不表示 M0/M1/ACCEPTED。

## 精确候选 Git 写路径

下列路径已获维护者对 CORE-001 的本地单批例外授权；CR-M0-002 全局状态、其他任务和其他写路径不变：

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

**本地批次状态：L-A/L-B 应用已获当前维护者授权，仅覆盖本文件所列 CORE-001 直接依赖和九个精确产品路径；完整 L-C、正式 M0/M1、全局任务状态及其他批次均不变。授权于本批产品 PR 交付时终止。**
