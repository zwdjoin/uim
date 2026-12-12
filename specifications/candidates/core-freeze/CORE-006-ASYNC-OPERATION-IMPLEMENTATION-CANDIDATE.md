# CORE-006 Async Operation：独立实施契约候选

状态：设计准备稿，待维护者批准；不是冻结接口、任务定义或代码授权。基线：UIM main `eae23cb207a3c7135f5ec57bbc1ed3a3cdf4a79e`，产品源含 CORE-003/004。本文只建议 CORE-006 单批私有组件；不修改正式任务 YAML、DAG、REQ/TC、ABI 或 GATE-M0/M1。

## 1. 功能目标、需求来源和边界

为单个 Core 提供有限容量的异步操作生命周期记录：受理请求、跟踪执行方报告、只接收一次结果、提供有界完成通知和结果读取、明确何时可释放资源。CORE-006 不实现执行 backend、HAL/Provider、跨线程 callback、安全授权/重试、持久化恢复、Poll、Timer、取消后强制中止，也不提供真实异步 worker。

正式 `UIM-ENG-CORE-006` 引用候选 `MVP-REQ-005` 与 `TC-CAND-005`，依赖 CORE-003、CORE-004、GATE-M0；状态仍 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`。REQuirement/TC 仍属候选，不能据此宣布正式验收。`M1-CONTRACT-GROUPS-CANDIDATE.md` §2.1、§2.3、§2.4 建议 ACCEPTED/RUNNING/CANCEL_REQUESTED/COMPLETED/FAILED/CANCELLED/OUTCOME_UNKNOWN、submit 前预留完成责任、结果由操作持有及等待超时与结果区分；是设计输入，尚非冻结规范。CORE-004 批准契约明确指出通用 FIFO push 不保留空间，完成容量需另行预留或另有有界完成队列。

CORE-006 的正式依赖不含 CORE-005。Timer 是未来超时来源之一，但 Operation API 仅接受显式的执行方 timeout/unknown 事件，不打开 Timer Manager、不排期、不依赖 CORE-005。CORE-007 后续可按其各自授权协调二者，不新增 DAG 边。

## 2. 私有接口候选

私有 C11 接口，所有调用同 Core 外部串行。状态候选：`ACCEPTED`、`RUNNING`、`CANCEL_REQUESTED`、`COMPLETED`、`FAILED`、`CANCELLED`、`OUTCOME_UNKNOWN`。终态标记需区分 `OUTCOME_UNKNOWN` 的“等待方当前无法确认”与底层执行责任静默：unknown 可由唯一匹配的迟到完成更新为已知终态；已知终态不可再转换。

```c
uim_operation_status_t uim_operation_manager_open(
    uim_core_t *owner, uim_handle_registry_t *handles,
    size_t operation_capacity, size_t completion_capacity,
    size_t max_request_bytes, size_t max_result_bytes,
    uim_operation_manager_t **out);
uim_operation_status_t uim_operation_submit(
    uim_operation_manager_t *, uint32_t kind, const void *request,
    size_t request_size, uim_operation_handle_t *out_handle);
uim_operation_status_t uim_operation_mark_running(
    uim_operation_manager_t *, uim_operation_handle_t);
uim_operation_status_t uim_operation_cancel_request(
    uim_operation_manager_t *, uim_operation_handle_t);
/* reason is retained only for private diagnostics; no public read API */
uim_operation_status_t uim_operation_mark_unknown(
    uim_operation_manager_t *, uim_operation_handle_t, uint32_t reason);
uim_operation_status_t uim_operation_complete(
    uim_operation_manager_t *, uim_operation_handle_t,
    uim_operation_result_kind_t, uint32_t result_code,
    const void *result, size_t result_size);
uim_operation_status_t uim_operation_status(
    const uim_operation_manager_t *, uim_operation_handle_t,
    uim_operation_state_t *out_state);
uim_operation_status_t uim_operation_read_result(
    const uim_operation_manager_t *, uim_operation_handle_t,
    void *buffer, size_t capacity, size_t *out_required,
    uint32_t *out_result_code);
uim_operation_status_t uim_operation_next_completion(
    const uim_operation_manager_t *, uim_operation_handle_t *out_handle,
    uim_operation_state_t *out_final_state, uint64_t *out_completion_sequence);
uim_operation_status_t uim_operation_ack_completion(
    uim_operation_manager_t *, uim_operation_handle_t);
uim_operation_status_t uim_operation_release(
    uim_operation_manager_t *, uim_operation_handle_t);
uim_operation_status_t uim_operation_manager_close(
    uim_operation_manager_t **);
```

每次成功 submit 固定预留一个 Operation record、request/result bytes 上限和专属 completion slot，均在配置的单个 pool 中预先计入 Core owner budget。submit 只在这些资源全部可用时受理；任何失败回滚所有预留，输出 handle 保持原值。每个 operation 最多产生一个 known-terminal completion record；unknown 是可查询状态，不产生最终通知。完成记录在 manager 内固定容量 FIFO，按完成发生顺序带不回绕 sequence，不与普通 CORE-004 FIFO 竞争。`next_completion` 的 handle/state/sequence 输出均为必需且非空；返回最早未 ack 记录，连续 peek 可重复返回同一记录直至 ack。空时返回 EMPTY 并清零全部非空输出。参数无效时返回 INVALID 且不改输出。ack 必须匹配该 operation 当前唯一未 ack completion；成功后归还 completion slot，重复/过期 ack 返回 INVALID_STATE 且不影响资源；operation record/result 保留至 release。CORE-004 FIFO 不改动，也不承担完成预留。

Request 在 submit 时按值复制；Result 在 complete 时按值复制到对应 operation 固定 result slice。caller 的缓冲区在 API 返回后即可复用。读结果使用 caller buffer，容量不足时报告 required size、不改状态、不消费 completion acknowledgment。request/result size 超限拒绝，不截断。

## 3. 状态、完成和取消语义

|状态|事件|候选规则|
|---|---|---|
|ACCEPTED|mark_running|转 RUNNING；仅外部串行执行方调用|
|ACCEPTED|cancel_request|可安全撤回且尚未交付 backend 时转 CANCELLED，记录唯一完成；若可能已交付则拒绝并保持原态|
|RUNNING|cancel_request|转 CANCEL_REQUESTED，仅记录请求；不代表执行停止、结果撤销或资源可释放|
|RUNNING/CANCEL_REQUESTED|timeout/unknown|仅由显式调用 mark_unknown 转 OUTCOME_UNKNOWN；reason 只保留供内部诊断、不承诺读取；等待超时不取消底层、不释放 buffer、不归还 slot|
|ACCEPTED/RUNNING/CANCEL_REQUESTED/OUTCOME_UNKNOWN|complete success/failure/cancelled|接受首个有效、匹配 handle 且执行方证明静默的结果；复制结果并产生一次完成记录，更新已知终态|
|任一已知终态|重复/冲突 complete|返回 DUPLICATE/INVALID_STATE，不改变结果、计数、资源或 completion record|
|OUTCOME_UNKNOWN|匹配迟到 complete|转唯一已知终态并产生该 operation 唯一 completion record；不重试业务|
|任意活动或 unknown 状态|release/manager close|BUSY。unknown 保留资源，除非底层明确报告静默/完成；超时与取消请求不构成静默|
|已知终态|ack completion|消费完成槽通知责任并归还一个 completion slot；结果与 operation slot 保留至 release|
|已知终态|release|仅当底层静默且 completion 已 ack 后成功；释放 handle、request/result slice 与预留槽|

`complete` 成功（含失败/取消结果）必须证明底层不再访问 request/resource；执行方不能证明时须调用 `mark_unknown` 或等待，不能虚报 FAILED/CANCELLED 以提前释放。迟到 completion 必须携带原 operation handle；CORE-003 lookup 在访问对象前核验 instance/slot/generation。release 后旧 handle 和重复完成均拒绝。`OUTCOME_UNKNOWN` 可查询但不产生最终完成通知。没有公共完成 callback、无并发 callback 安全保证；将外部完成转入 Core 的线程/ISR 入口属于后续 HAL/Host 契约。

超时不由 CORE-006 自行测时或 schedule。外层在自己拥有的 deadline 事件发生后调用 `mark_unknown`；如果希望 timer 事件自动关联 operation，须经 CORE-007/适用 HAL 后续契约明确集成。此候选不宣称完整 timeout/Timer 语义。

## 4. 精确建议写集及排除范围

允许修改（仅在本契约获批后）：

- `core/runtime/operation_internal.h`
- `core/runtime/operation.c`
- `core/CMakeLists.txt`
- `tests/core/test_operation.c`
- `tests/core/CMakeLists.txt`

不允许修改：`include/uim/core.h`、`core/runtime/device.c`、`device_internal.h`、CORE-003/004/005 文件、公共 ABI、HAL/Platform/DES/Simulator/Provider/资源代码、正式 `engineering/tasks/**`/REQ/TC/Gate/DAG/source_manifest，以及 CORE-005 候选文件。若既有构建路径不匹配，先请求范围决定。

## 5. 有界资源和安全约束

Manager 配置有限非零 operation_capacity=Q 与 completion_capacity=C；`Q == 0 || C == 0` 时 open 返回 INVALID_CONFIG（建议 C=Q，待批准）。最大 request/result bytes、Q 个 operation record/request/result slice、C 个 completion slot、pool 元数据/对齐开销都计入 owner budget，checked arithmetic 溢出先拒绝。Open 一次申请固定 backing block；运行 API 不调用 allocator。Submit 同时预留 operation、completion slot 和一个 completion sequence credit，失败全部回滚；request/result slice 直到 release 保持占用。序号只在 known terminal result 时按完成顺序分配；任一已受理 operation 已保证有序号 credit。`sequence_next` 从1起；submit 仅当 `[sequence_next, UINT64_MAX]` 可用序号数量大于尚未完成 operation 的 reserved credits 时受理，比较不得溢出。完成时消费该 operation 的 credit 并分配 next sequence；MAX 可用一次，之后 manager 停止新 submit，但既有 credits 均可完成。ack 只归还 completion slot，不能复用 Q 个 operation 容量；只有 release 后 operation capacity 才恢复。普通 FIFO 不能预留，完成记录使用独立有界槽。

Handles 使用现有 registry，Manager 不自行产生第二种句柄。registry capacity 由调用方统一配置，必须为活跃 operation 和其它对象预留足够 slot；绑定失败时 submit 全回滚。Manager 不拥有 registry；关闭前无 operation handle/完成责任。pool 归属 owner；owner destroy preflight 仍由现有 Core memory 层负责。无全局可变设备状态、锁、线程、动态内存或 OS 调用。

## 6. 可执行测试与候选验收

独立 `test_operation` CTest，空测试收集失败。精确 PR Head 执行 Debug strict C11、ASan+LeakSanitizer、UBSan、既有 Core/handle/queue/C/C++ ABI 回归；证据需记录源 SHA、命令、退出码、原始日志。候选场景：

1. Q 个 operation 接受、Q+1 拒绝且 handle 输出不变；ack 不释放 operation/request/result 容量，必须 release 后复用；C 个 completion 满时拒绝 submit，ack 归还 completion slot，但 operation 容量仍须 release。owner budget exact/short、算术溢出、共享实例及 allocator 错误/错位回滚。
2. request/result 复制；超长/NULL 组合；result too-small 保持可重读；每 slot 边界与 sanitizer。
3. 所有允许/拒绝状态转换表；取消先于交付可取消，交付后只 CANCEL_REQUESTED；取消不能释放资源；明确静默之前 release/close BUSY。
4. 首个成功/失败/取消结果均只占一 completion slot；普通 event queue 满不影响 completion；C 个 completion 未 ack 后新 submit 拒绝；重复 peek 返回同一最早通知，空 peek 清零输出，ack 一次成功且重复 ack 拒绝；ack 恢复 completion 槽，operation slot 仍须 release 才恢复。
5. completion sequence 从 UINT64_MAX-1 开始，先受理两个 operation，再反序完成，分别得到 MAX-1/MAX；已受理操作均获保证序号，之后新 submit 拒绝；MAX credit 被未完成操作预留时不得超额接收，完成后不回绕。
6. 重复相同/冲突完成、unknown 后迟到完成更新原 slot 且不新增通知；已知终态重复完成、已释放旧 handle、跨实例/旧 generation 完成都拒绝且不触碰新对象。
7. timeout mark_unknown 不伪装已取消/静默；unknown 不自动重试；manager/Core STOPPED 后仍保留未静默 operation，完成+ack+release 后正常关闭与 destroy。
8. Completion record 查询与 ack 顺序、每条恰好一次；close 活跃时 BUSY、release 时序及全部预算归还；生产库无测试注入符号。

## 7. 依赖、GATE-M0 与授权边界

实现前须另行批准本文接口/状态/容量语义、测试及五条精确路径。正式 DAG 依赖 CORE-003、CORE-004、GATE-M0，不依赖 CORE-005；DAG 不因推荐先实施 CORE-005 而改变。CORE-003/004 已在主线；GATE-M0 仍未通过。批准者须明确是否授权在维持该正式依赖不变、正式任务仍阻塞且 M0/M1 未验收的情况下使用已存在 M1 L-A 局部例外执行。未批准则不得开工。L-A 不自动授权本具体切片，且该批仍受 3/6 到 6/6 或 2026-12-16T16:00:00Z 孰先复评；不续期。批准不生成 lease/fencing、不改任务或验收状态。

## 8. 风险及需决策项

主要风险为 unknown 状态何时可最终静默、完成槽占用直到 consumer ack/release 造成 backpressure、registry 容量竞争、result 最大预算可能大，以及执行方误报静默。推荐 submit 前完整预留固定 record/request/result/completion 资源；unknown 时保留并拒绝复用；完成只接受一次；独立 completion ring 不修改普通 FIFO；结果显式 ack 后再 release。请批准者确认容量是否采用 Manager-wide 固定 `capacity × (max_request + max_result + record)` 上限，ack/release 的分别作用，及哪些上游可调用 `complete` 并对静默证明负责。
