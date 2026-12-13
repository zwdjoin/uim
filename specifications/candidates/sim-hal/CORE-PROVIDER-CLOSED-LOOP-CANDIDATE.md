# 真实 Core / Simulator 温度采样闭环：最小产品契约候选

**状态：候选设计，独立设计评审通过，待维护者批准。** 设计基线为 UIM main `c1d51499fee99dcdad6e844d82c2f8b704670cf3`。本文件只准备接口、实施切片和验收契约；不批准 Producer、公共 ABI、CORE-008、CAP-001 或 HAL-002 的实现，不修改正式任务、DAG、REQ/TC、GATE-M0 或验收状态。

本文补充而不改写 `CORE-HOST-FACING-ABI-CANDIDATE.md`（候选正文 SHA256 `e3ba19bcf900bdf65affa73e0dd37122814d67fd94552de02e61b6223cf6748b`）。既有候选 ABI 版本、time/config/poll/event/completion 结构及 `completion_consume` 名称是基础；本文只增加真实工作生产和 Provider 交互所需的候选接口。若两文有冲突，须先由维护者决定并修订候选，不视为本提案自动改写既有 ABI。

## 1. 产品目标与层次决策

目标场景是一个显式配置的虚拟温度 Provider，在真实 C11 Device Core 中产生采样工作，由 C++17 Runtime Host 经稳定公共 C ABI 驱动 Core，并用真实 Timer Manager、Operation Manager、DES 与 HAL-001 完成请求、响应和结果消费。

工作生产必须在 **Core Runtime**：Core 持有采样源、Timer、Operation、请求与完成记录；Timer 到期后 Core 创建 Operation 并发布 Provider 请求。Host 负责 Poll 时间、读取请求、调用仿真 Provider、将响应交回 Core，以及消费完成结果。Host 不创建替身 Core、不 include `core/runtime/*_internal.h`，也不通过 C++ callback 直接进入 Core。

首个场景采用明确配置的单一 Provider endpoint 和一项采样源。`provider_id` 是 Core→Host 的不透明路由键；Host 未配置该 endpoint 时应向 Core 回报确定的失败结果。初始场景不宣称设备自动发现、Manifest、多个 Capability 实例或 Desired/Reported 同步。

因此：

- **完整 Capability Framework / CAP-001 不是首个闭环的必要条件。** 单设备、显式 endpoint 可覆盖异步运行时集成，但不证明能力发现或 REQ-008。
- **CORE-008 Provider Registry 也不是正式 HAL-002 的 DAG 前置，且不必先于显式 Host endpoint 路径实现。** 正式 DAG 的 HAL-002 依赖是 CORE-007、SIM-004、GATE-M0；CORE-008 依赖 CORE-001/003/GATE-M0，CAP-001 依赖 CORE-008/GATE-M0。后续要由 Core 发现、替换或报告 Provider 时，CORE-008/CAP 路径再提供相应功能。本文不增加依赖边。
- 单设备闭环不能代替完整 Sensor 产品链。正式任务 `SENSOR-001` 还依赖 WORLD-002、SIM-005、ENE-001；HAL-005 依赖 SENSOR-001/HAL-002；CAP-003 依赖 CAP-002、CORE-006、HAL-005、RES-002。该场景只验证真实 Core 的异步 Provider 工作路径，不宣称真实值隔离、能源/资源核算、自动发现或正式 M1 验收。

## 2. 权威来源、任务关系与证据边界

| 来源 | 实际内容与状态 | 对本设计的作用 |
|---|---|---|
| 维护者确认的 D3/D5 及本次场景决定 | 先仿真、C11 Core/C++17 Simulator、统一 C ABI/HAL；温度采样为设计方向 | 支持真实 Core 运行于 Simulator 的目标，不冻结具体 API 或样本语义 |
| `UIM-ENG-CORE-006.yaml` / `MVP-REQ-005` / `TC-CAND-005` | Operation；状态仍 CREATED / proposed / BLOCKED_PENDING_DEFINITION；需求和测试为候选 | 复用现有 Operation 生命周期、预留完成容量、结果复制与 unknown 语义 |
| `UIM-ENG-CORE-007.yaml` | Poll；依赖 CORE-005、CORE-006、GATE-M0；当前为 CREATED / proposed / BLOCKED_PENDING_DEFINITION | 复用主线私有 Poll/next-wake 行为；本提案不改变正式状态或 DAG |
| `UIM-ENG-CORE-008.yaml` / `MVP-REQ-014` | Provider Registry / Provider 替换；依赖 CORE-001/003/GATE-M0；任务待定义 | 说明 Provider registry 是后续通用能力；不是正式 HAL-002 直接依赖 |
| `UIM-ENG-CAP-001.yaml` / `MVP-REQ-008` | Capability 实例；依赖 CORE-008/GATE-M0；任务待定义 | 本场景单 endpoint 不验证多个实例，不把它设成技术前置 |
| `CAP-002/003/004`、`HAL-003/005`、`SENSOR-001` | 自动发现、能力调用、Manifest、Virtual Discovery/Sensor、温度模型；均为候选任务且各有正式依赖 | 后续完整传感/能力闭环路径，不能由此场景绕过或提前宣称完成 |
| S1 `experiments/mvp-s1` | `uim_s1_provider_t` 同步 `enumerate/read_temperature`、S1 Core 在调用时同步读温度；S1 Simulator 用时间序列查值 | 只借用显式 Provider 数据、时间点查询和边界测试思路；不复用为产品 ABI、不替代 Core Operation/Timer/Host |
| main 产品代码 | `core/runtime/{timer,operation,poll,event_queue,handle}.c` 是独立私有组件；Timer 收集事件、Operation 持有请求/结果并预留完成槽、Poll 有界地产生 deadline/readiness。尚无 Runtime manager assembly、公开 Poll/Provider request/response ABI，也无产品 Runtime Host | 是实现能力和缺口判断的依据，不代表需求冻结 |

现有 CORE-005/006 候选已明确：CORE-006 本身不依赖 Timer、不创建执行 worker；`OUTCOME_UNKNOWN` 保留底层完成责任，唯一匹配的迟到结果可更新至已知终态；取消请求不表示底层已静默。以下提案沿用这些规则，不让超时或取消自动释放仍可能被 Provider 使用的资源。

## 3. 候选接口及关键行为

### 3.1 Core Runtime / ABI 基础切片

在 `include/uim/core_runtime.h` 新增独立的版本化公共 C ABI，保持 `include/uim/core.h` 当前结构、签名和符号不变。建议接口族：

```c
uint32_t uim_core_runtime_abi_version(void);
uim_status_t uim_core_runtime_open(uim_core_t *,
    const uim_core_runtime_config_v1_t *, uim_core_runtime_t **out);
uim_status_t uim_core_runtime_poll(uim_core_runtime_t *,
    const uim_time_point_v1_t *, uint64_t max_timer_events,
    uim_core_poll_result_v1_t *out);
uim_status_t uim_core_runtime_operation_submit(uim_core_runtime_t *,
    uint64_t provider_id, uint32_t operation_kind,
    const void *request, uint64_t request_size,
    uim_operation_id_v1_t *out_id);
uim_status_t uim_core_runtime_provider_request_next(uim_core_runtime_t *,
    uim_provider_request_v1_t *out_view, void *request,
    uint64_t capacity, uint64_t *out_required);
uim_status_t uim_core_runtime_provider_respond(uim_core_runtime_t *,
    const uim_operation_id_v1_t *, uint32_t outcome, uint32_t result_code,
    const void *result, uint64_t result_size);
uim_status_t uim_core_runtime_operation_mark_unknown(uim_core_runtime_t *,
    const uim_operation_id_v1_t *, uint32_t reason);
uim_status_t uim_core_runtime_operation_status(const uim_core_runtime_t *,
    const uim_operation_id_v1_t *, uim_operation_view_v1_t *out);
uim_status_t uim_core_runtime_operation_cancel(uim_core_runtime_t *,
    const uim_operation_id_v1_t *);
uim_status_t uim_core_runtime_provider_cancel_next(uim_core_runtime_t *,
    uim_provider_cancel_v1_t *out_view);
uim_status_t uim_core_runtime_completion_peek(const uim_core_runtime_t *,
    uim_completion_view_v1_t *out);
uim_status_t uim_core_runtime_completion_consume(uim_core_runtime_t *,
    const uim_operation_id_v1_t *, void *result, uint64_t capacity,
    uint64_t *out_required);
uim_status_t uim_core_runtime_quiesce(uim_core_runtime_t *);
uim_status_t uim_core_runtime_close(uim_core_runtime_t **inout);
```

`operation_submit` 是通用异步 Provider 调用入口，可由设备侧产品逻辑调用；它不为测试提供注入路径。后续周期采样使用同一 Provider request/Operation 路径。Host 无权构造/改写 Core Operation 内部句柄。`poll`、时间、配置、事件和完成结构继续沿用既有候选，不改变签名和字段布局。

### 3.2 Provider 请求与 Operation

- `provider_id`、`operation_kind`、request bytes、接收顺序及公共 opaque ID 均存入 Operation 固定容量记录；`max_request_bytes` 只计 payload bytes，route/id/sequence 等元数据另计入固定 Operation record bytes，不另设无界请求队列或 ID map；新增字段及对齐字节计入 operation pool/Core allocator budget，`operation_capacity` 是共同上限。Provider request 按接收序号扫描记录，不需要独立动态队列。成功 submit 同时预留 Operation slot 和唯一 completion slot/sequence credit；任何容量、预算、句柄或序号错误全回滚，out ID 不变。ID 是 Core 生成的两个不透明 64 位字，仅在所属 runtime 有效；实现使用现有 Handle Registry 的类型/代际校验绑定 Operation 记录，不承诺保密性，字段位模式不属于 ABI。序号或 generation 耗尽时返回 EXHAUSTED，不复用仍有效或可能被 Host 持有的 ID。
- `provider_request_next` 按成功受理顺序返回最早未交付的 Accepted 请求。缓冲区不足只写 `out_required`，请求仍可读且状态不变；成功复制后该 Operation 转 RUNNING，request bytes 在 Operation 确认静默并释放前仍由 Core 保留。
- `provider_respond` 只接受匹配该 runtime/Core 的有效 opaque ID。Provider 必须证明不再读取 request/访问关联资源后才可提交已知 success/failure/cancelled；Core 复制 response bytes。未知 ID、跨 Core、旧 generation、过大结果或重复已知完成拒绝且不更改状态和所有权。
- `operation_status` 只读返回 Accepted/RUNNING/CANCEL_REQUESTED/OUTCOME_UNKNOWN 或已知终态、provider_id、request/result size 和 sequence；不含 payload，也不消费队列。Host/Provider 的等待超时不是 Core 完成。Host 可在自己的 DES deadline 上调用 `operation_mark_unknown`；这不释放 Operation/request，也不自动重试。OUTCOME_UNKNOWN 不产生最终完成通知；唯一匹配的迟到 Provider response 可产生一个已知终态和一个 completion。底层永不静默时 close/release 返回 BUSY，不能伪造取消或释放仍被引用的 buffer。
- completion 复用既有候选中的有界 FIFO 和 `completion_consume`。peek 非消费；容量不足只报告 required size，保留 completion/result。成功后要求 ID 匹配 FIFO front completion，按既有顺序复制结果、ack completion、release Operation，并原子通知 periodic source 释放 inflight credit/rearm。若实现无法原子完成这些步骤，需返回无状态变化的错误，不能丢通知或半释放。
- `operation_cancel` 对 Accepted 且尚未交付的 Operation 生成唯一 CANCELLED 终态；对 RUNNING 转 CANCEL_REQUESTED；重复调用在 CANCEL_REQUESTED 时幂等成功，对 UNKNOWN 或已知终态返回既有 INVALID_STATE 且不改变状态。Host 通过 `provider_cancel_next` 观察最早未完成的取消命令。该接口扫描 Operation 固定记录，不另分配队列；命令含 opaque ID/provider 路由键，不含请求字节。它是可重复读取且公平轮转的级别触发通知；每次成功读取后游标移动到返回 sequence，扫描严格大于游标的最小未完成取消 sequence，若不存在则回绕到最小 sequence。Provider 静默确认前命令仍在记录内并会在一轮后再次返回，不会因遍历而丢失；Host 应对取消执行幂等处理。结构校验失败不改状态。Host 确认 Provider 已停止且不会再访问 request 后，以匹配 ID 的 `provider_respond(CANCELLED)` 确认静默。无法确认时仍保持 CANCEL_REQUESTED/UNKNOWN，close BUSY。取消请求本身不算静默。周期 source stop 对 RUNNING 操作使用同一取消路径，不撤回已交付请求。

### 3.3 ABI、时间与生命周期

- 新增独立 `core_runtime.h`，所有 ABI 结构用固定宽度整数、`struct_size`、`abi_version`、零保留字段；长度/容量采用 `uint64_t` 并在转 `size_t` 前检查溢出。opaque operation ID 为固定 128-bit、非零、仅在创建它的 Core/runtime 有效；不暴露现有 `{instance_domain,slot,generation}` 内部布局。
- `uim_time_point_v1_t` 候选含 `time_domain_id`、`epoch_id`、绝对 `nanoseconds`、`uncertainty_ns`。仿真 v1 只接受非零一致 domain/epoch 与 `uncertainty_ns==0`；Domain/Epoch 不匹配、时钟回退、加法溢出都拒绝且不改状态。虚拟时钟精确不代表物理时钟精度。HAL-001 本身只提供 scalar virtual `now_ns`；由单个 Host 绑定该 HAL 与唯一 DES 时钟，并在 ABI 边界提供 domain/epoch；不同 Clock/Epoch 运行不可混用。错误值沿用既有 Host-facing ABI 候选映射；本文不重编号或重定义 `uim_status_t`。
- version 1 仅新增头文件与符号，不改已有 `core.h` ABI。所有结构精确校验长度/版本/保留位；不兼容行为用新版本类型/符号，不在原地改变 v1。没有 C++ 类型、异常、`size_t`、`bool` 或 STL 跨 ABI。
- `runtime_open` 只在 Core READY、start 前成功；一次性事务创建 Handle Registry、Public Event Queue、Timer Manager、Operation Manager 及其固定存储，并计入 Core allocator budget。失败逆序回滚且 out 为空；回滚不变量故障留下可显式恢复的 faulted runtime，Core 不可 start/destroy 直到 close 恢复。一个 Core 同时最多一个 Runtime。
- `runtime_poll`、Provider request/response、result read 均由调用方按单 Core 外部串行使用；Core 不创建线程、不执行 Host callback、不读 wall clock、不自动 sleep。`quiesce` 禁止新工作但保留所有已接受的 Provider request/result；显式 drain 后方可 stop/close/destroy。存在活动/unknown Operation、Timer 或未消费完成时 close 返回 BUSY 且保留 assembly。

### 3.4 周期 Producer 契约

独立的 Core Producer 切片新增 generic periodic work source API，例如：

```c
uim_status_t uim_core_runtime_periodic_source_start(
    uim_core_runtime_t *, const uim_periodic_source_config_v1_t *,
    uim_periodic_source_id_v1_t *out_source);
uim_status_t uim_core_runtime_periodic_source_stop(
    uim_core_runtime_t *, const uim_periodic_source_id_v1_t *);
uim_status_t uim_core_runtime_periodic_source_status(
    const uim_core_runtime_t *, const uim_periodic_source_id_v1_t *,
    uim_periodic_source_view_v1_t *out);
uim_status_t uim_core_runtime_periodic_source_release(
    uim_core_runtime_t *, const uim_periodic_source_id_v1_t *);
```

`uim_provider_request_v1_t` 和 `uim_provider_cancel_v1_t` 均为固定宽度 v1 输出结构：`uint32_t struct_size, abi_version, command, operation_kind; uint64_t provider_id, sequence, request_size; uim_operation_id_v1_t operation_id; uint64_t reserved[2]`（cancel 结构保留 `request_size` 但必须为 0）。请求 bytes 由独立 buffer 输出；buffer 不足时只写 `out_required`，view、Operation 状态和 FIFO 顺序不变。`provider_cancel_next` 返回 `EMPTY` 时不改输出；成功读取是观察操作，不消费 cancel command。Host 可重复查询同一 Operation，直到 `provider_respond(CANCELLED)` 证明静默或其他唯一响应结束 Operation，因此临时无法取消时不会丢失取消意图。两结构的所有输出字段只在成功时写入。`provider_respond(CANCELLED)` 是 Provider 静默确认，不需要额外 ack API。Runtime `poll` 精确保留既有 Host ABI 的 `max_timer_events` 参数和 CORE-007 返回映射；producer 不引入 `work_budget`。一次 Timer due 最多引出一次 trigger 和一次 admit 尝试，二者均在该 due event 的有界处理范围内。

`uim_operation_view_v1_t` 布局为 `uint32_t struct_size, abi_version, state, reserved0; uint64_t provider_id, sequence, request_size, result_size; uint64_t reserved[2]`。state 固定取 `ACCEPTED=1`, `RUNNING=2`, `CANCEL_REQUESTED=3`, `OUTCOME_UNKNOWN=4`, `SUCCEEDED=5`, `FAILED=6`, `CANCELLED=7`；查询不复制 request/result。`uim_periodic_source_view_v1_t` 布局为 `uint32_t struct_size, abi_version, state, reason; uint64_t provider_id, source_sequence, next_deadline_ns; uint64_t reserved[2]`；source state 固定取 `ARMED=1`, `STOPPING=2`, `STOPPED=3`, `FAILED=4`, `EXHAUSTED=5`，deadline 使用既有 runtime time domain/epoch。reason 固定为 `NONE=0`, `PROVIDER_FAILURE=1`（FAILED）, `TIME_OVERFLOW=2`, `SEQUENCE_EXHAUSTED=3`, `HANDLE_EXHAUSTED=4`, `INTERNAL_INVARIANT=5`（FAILED 或 EXHAUSTED）；其他取值保留。`uim_provider_request_v1_t`、`uim_provider_cancel_v1_t`、`uim_operation_view_v1_t` 和既有 ABI 的所有 out struct 均要求调用方先写期望的 `struct_size` 与 `abi_version`；库在成功时保留这两个头字段并写其余输出，保留位为零。任何 null、错 size/version、非零 reserved、无效 opaque ID、wrong owner、非法状态和 capacity conversion overflow 返回既有 ABI 对应错误，且除 `BUFFER_TOO_SMALL` 时仅写 `out_required` 外，全部输出和运行态保持原样。`EMPTY` 不修改任何输出；`BUFFER_TOO_SMALL` 不消费请求/结果/完成。既有 ABI 候选已定义的错误值/映射为唯一来源，本补充不创建新的 status 编号。`periodic_source_status` 的输出为调用方初始化的 `uim_periodic_source_view_v1_t`，仅成功时写入状态、原因和 deadline。

`uim_periodic_source_config_v1_t` 固定布局含 `uint32_t struct_size, abi_version; uint64_t provider_id; uint32_t operation_kind, flags; uint64_t period_ns; uim_time_point_v1_t first_deadline; uint64_t template_size; const void *template_bytes; uint64_t reserved[2]`。`struct_size` 精确为 `sizeof(uim_periodic_source_config_v1_t)`，`template_size` 只计 pointed buffer 的 payload bytes；空模板用 NULL 与 size 0，其余情况指针须非空，Core 在调用返回前按值复制且不保留指针。`uim_periodic_source_id_v1_t` 为两个不透明 64 位字。`periodic_source_start` 只在容量、时间、版本/保留位均通过预检且 Timer/source/template 资源一次性预留后写 out ID；失败不改输出或运行态。source ID 使用 Handle Registry 的 type/generation 校验并在 STOPPED/FAILED/EXHAUSTED 后继续有效，直到 `periodic_source_release` 成功释放；重复/过期 ID 返回既有 owner/stale error。

Runtime `close` 仅在所有 Operation/Timer/Event/Completion 均排空且所有 source 已先达到 STOPPED/FAILED/EXHAUSTED 并显式 `periodic_source_release` 后成功。终态但未释放的 source handle 仍占用 source slot，close 返回 BUSY 且完整保留 runtime；close 不暗中释放用户仍可查询的 source handle。

source 容量不增加另一组无界或运行期增长配置：上限等于 runtime `timer_capacity`，每个 source 的 template 最大 `max_request_bytes`，开 Runtime 时以 checked arithmetic 预留最多 `timer_capacity * max_request_bytes` 的固定 template pool，并计入 Core allocator budget。每个已接受 source 占一个 Timer slot、一个固定 source record 和一个 bounded trigger slot；trigger queue 容量等于 source capacity。实际请求 template 仅占其长度，trigger 记录只存 source ID/generation、due time 和 sequence。超出上限或 budget 时返回 EXHAUSTED/BUDGET 并保持无部分 source。该预算上限显式可算但偏保守，后续可通过新版 config 改善，不在 v1 隐式增长。

source 状态固定为 `ARMED=1`, `STOPPING=2`, `STOPPED=3`, `FAILED=4`, `EXHAUSTED=5`，status 是只读查询。`periodic_source_start` 要求 Core/Runtime 已 RUNNING 且至少一次成功 Poll 建立当前时间；`first_deadline` 必须与 runtime time domain/epoch 匹配且不早于最近成功 Poll；`period_ns` 非零。Timer 到期事件/trigger 带 source handle generation；stop 在 due trigger 已入队但尚未生成 Operation 时递增 generation，Poll 在其既有 timer-event budget 内将过期 trigger 丢弃，不能创建 Provider request。Accepted 未交付请求可转 CANCELLED completion；RUNNING 则转 `STOPPING` 并产生取消命令，只有 Provider 静默确认并 completion consume 后成为 STOPPED；UNKNOWN 未解决时持续 STOPPING 且 close BUSY。`periodic_source_release` 仅接受 STOPPED/FAILED/EXHAUSTED 且无 Operation、Timer、trigger 引用的 source。source create/stop/status/release 均不超出其固定 pool；stop 对 ARMED timer 的 disarm 是同步原子操作，已到期但尚未取出的 event 通过 generation 在 Poll 时失效。用户调用时 source_stop 立即返回成功表示停止请求已登记，不表示底层 Provider 已静默；调用方查 status 得到 STOPPING，达到终态后方能 release。

它是通用 Provider work source，不含温度专用字段。首版每 source 同时最多一个 Operation；Timer 到期时 Core 在 Poll 内为其创建 Operation/Provider request。Timer trigger 与 Operation 接受必须无丢失：只有 Operation record/request/completion credit 全部预留成功才消费 trigger。Operation capacity/completion credit 暂时满时 trigger 保留；触发转换工作受既有 `max_timer_events` 约束，每个到期 Timer 最多产生一个 trigger，至多尝试一个对应 Operation admit，不新增第二个预算单位或即时忙循环。若 due event/trigger 队列满，遵从 CORE-007 现有有界 partial-progress/QUEUE_FULL 语义；不覆盖、不静默丢 tick。临时容量不足保留 trigger 并等待下一次 Poll；序号/generation 耗尽、request template 配置不可能满足或不可恢复的内部一致性错误会令 source 置 EXHAUSTED/FAILED、disarm Timer 并释放其 trigger credit，status 可观察原因，终态 source slot 保留到显式 release。Poll 期间对“队列满且 trigger 保留”的状态沿用 CORE-007 partial-progress 返回；后续没有 due Timer 时该 trigger 尝试计入下一次至少一个 `max_timer_events` 的 Poll 工作窗口，不能用零预算 Poll 或 `IMMEDIATE_WORK` 造成无界自旋。

建议 v1 cadence 为 **固定延迟**：Host 必须先以当前 HAL/DES 时间成功 Poll，再消费已就绪 completion；source 在结果成功消费释放时，以最近成功 Poll 的虚拟时间为基准 arm `now + period_ns`。因此不增加另一个时间输入，重排沿用 Poll 的 domain/epoch。Poll 未推进时消费结果，周期就从相同的上次 Poll 时间算起。若 `now + period` 溢出，`completion_consume` 仍必须原子消费结果并将 source 置 EXHAUSTED（不能让已交付 completion 因重排失败卡住）；status 可读该状态。Provider 已知失败消费后 source 置 FAILED，不自动重试。同一 source 不重叠；Provider 慢或 result 未消费时该 source 暂停，不累计无限 tick、不静默跳过 tick、不制造 catch-up burst。每个 source 的未完成 trigger/request/Operation 都占用其固定预算。

停止未到期 source 会原子 disarm Timer 并进入 STOPPED。stop 对已入队但未转为 Operation 的 trigger 令其 generation 过期；trigger 在 Poll 有界处理时被回收。Accepted 未交付请求可撤回并发唯一 CANCELLED completion，source 在该 completion 消费后进入 STOPPED；RUNNING 请求进入 STOPPING，按前述取消命令/静默确认处理；UNKNOWN 不释放资源。Provider failure 是已知终态，completion 消费后 source 进入 FAILED；v1 不自动重试。

## 4. 三个最小独立实施切片

以下为**候选产品切片名称**，不是新增/改写的正式任务 ID 或 DAG 边。精确路径是未来局部实施契约的最大写集，不是当前代码授权。

### 切片 1：Core Runtime Assembly 与通用 Provider Operation C ABI

- **目标/来源：**让真实 Core 可以被 C/C++ Host 创建并驱动有界异步请求与结果；来源 D3/D5、CORE-001/003/004/006/007 主线能力、既有 `CORE-HOST-FACING-ABI-CANDIDATE.md`。候选 REQ-005/TC-CAND-005 和 REQ-065/066 未验证。
- **接口/行为：**§3.1–3.3 的 open/poll/submit/request/response/unknown/completion/result/quiesce/close；本片不添加周期 source、不实现 Provider registry/discovery。
- **真实依赖：**主线 Core lifecycle + CORE-003 handles + CORE-004 queue + CORE-006 Operation + CORE-007 Poll；按 assembly 使用 Timer/Poll。Formal GATE-M0 依赖原样保留。本片无新增正式 DAG 依赖。
- **最大精确路径：**`include/uim/core_runtime.h`; `core/runtime/core_runtime_internal.h`; `core/runtime/core_runtime.c`; `core/runtime/device_internal.h`; `core/runtime/device.c`; `core/runtime/handle_internal.h`; `core/runtime/handle.c`; `core/runtime/event_queue_internal.h`; `core/runtime/event_queue.c`; `core/runtime/timer_internal.h`; `core/runtime/timer.c`; `core/runtime/operation_internal.h`; `core/runtime/operation.c`; `core/runtime/poll_internal.h`; `core/runtime/poll.c`; `core/CMakeLists.txt`; `tests/core/test_core_runtime.c`; `tests/core/test_core_runtime_abi.c`; `tests/core/test_core_runtime_abi.cpp`; `tests/core/CMakeLists.txt`。
- **路径必要性：**新增公共 header 和 runtime assembly 是 ABI 本体；`device*` 负责 core-owned attach/detach/start/destroy busy guard；`handle*` 为新增 Operation/source opaque ID 做类型与 generation 校验；`operation*` 保存 route/ID/sequence 并暴露 bounded request/cancel 扫描；`event_queue*` 只为适配当前 Timer/Poll 的 FIFO event 生产消费；`timer*` 只为 assembly 构造/关闭及 ABI Poll deadline 适配；`poll*` 只封装既有 CORE-007 Poll，不改算法/语义；CMake 与三个测试文件分别注册 C11 实现、C ABI 布局和 C++17 公共头 link probe。每个文件都须由具体编译或集成缺口证明需要改动；最大路径不要求全部实际修改。
- **资源/生命周期：**open 的 manager/队列/句柄固定容量和 payload bytes 全计入 Core budget；Request/Result 按值复制；submit 预留唯一完成容量；单 Core 外部串行；关闭必须无活动/unknown Operation、未读 Event/Completion/Timer。
- **验收：**C11/C++17 ABI/header/layout/link 测试；单 Core 正常 request→response→completion→result consume；too-small buffer/队列与 Operation 容量满/预算耗尽/序号耗尽/invalid or stale ID/重复与迟到响应；取消、unknown 保留与 drain；两 Core handle/queue 隔离；open 各阶段失败逆序回滚；Core open/close 状态和旧 ABI 回归；Debug/ASan/LSan/UBSan。
- **ABI/模块影响：**仅新增 `core_runtime.h` 符号，保持 `core.h` 原样；Core 内部增加 manager assembly，Simulator 不 include private headers。
- **风险/评审：**最大风险是关闭时部分 manager rollback、unknown 操作安全回收、公共 ID 与私有 generation 映射。建议 Provider response 和 completion consume 采用预检后原子状态提交。独立设计评审通过；评审缺陷（取消可恢复、ID/路由有界预算、状态查询、输出契约）已修正。该结论不代表实现审查。

### 切片 2：Core 通用周期 Provider Work Source

- **目标/来源：**Timer 到期由 Core 生成 Operation/Provider request，直接复用切片1 ABI；温度是首个配置，不硬编码为运行时类型。来源 D2/D3/D5 与本次场景确认；候选 REQ-005/014/064 仍待验证。
- **接口/行为：**§3.4 `periodic_source_start/stop/status/release`; Provider key + opaque operation kind + request template + period/first deadline；one in-flight per source；fixed-delay/no catch-up；source result 经 `completion_consume` 消费后重新 arm；RUNNING stop 使用通用取消命令并等待静默确认。
- **真实依赖：**切片1；现有 CORE-005 Timer、CORE-006 Operation、CORE-007 Poll；保留各自 GATE-M0 正式依赖。本排序不增加 DAG 边。CORE-008/CAP-001 不设为当前技术前置。
- **最大精确路径：**`include/uim/core_runtime.h`; `core/runtime/provider_source_internal.h`; `core/runtime/provider_source.c`; `core/runtime/core_runtime_internal.h`; `core/runtime/core_runtime.c`; `core/runtime/poll_internal.h`; `core/runtime/poll.c`; `core/runtime/event_queue_internal.h`; `core/runtime/event_queue.c`; `core/CMakeLists.txt`; `tests/core/test_provider_source.c`; `tests/core/test_core_runtime.c`; `tests/core/CMakeLists.txt`。
- **资源/生命周期：**source capacity=`timer_capacity`，模板上限=`max_request_bytes`，source template pool、1 inflight/source、trigger queue 全在 runtime open 时按 checked finite budget 预留；request metadata/bytes 仍占 Operation record；generation 使 stop 后 queued trigger 失效；Provider response/completion consume/timeout 情形明确持有/释放来源；Operation full 不丢 tick；所有时间加法 checked。
- **验收：**deadline 前不产生请求；等时/超时产生一次请求；同刻稳定顺序；预算分段 Poll 无丢请求；capacity 满后保留触发并在 Operation 释放后重试；provider delay/failure/unknown/late response；stop 在未到期、Accepted、RUNNING、unknown 四态；两个并行 RUNNING Operation 同时取消，首项长期 unknown 时公平游标仍使第二项 cancel 可读，回绕后首项仍可重读；跨 `UINT64_MAX`；同输入重复输出一致；Core 回归及 sanitizer。
- **ABI/模块影响：**扩展尚未发布的 `core_runtime.h` v1 候选；不改 `core.h`，不提供温度专属公共字段，不使用 Core/Host callback。
- **风险/评审：**触发队列与 Operation reservation 的原子性及固定延迟 cadence 仍须维护者决定。独立设计评审通过；评审缺陷（容量推导、Poll 时间基准、generation 失效、永久错误进展及公平取消）已修正。该结论不代表实现审查。

### 切片 3：HAL-002 Simulation Runtime Host + 虚拟温度 Provider

- **目标/来源：**把实际 C Core 加入 C++17 DES，使用 HAL-001 wake token 驱动 poll，Host 调用确定性虚拟温度 Provider 并提交结果。来源 D3/D5、本次温度闭环决定、formal HAL-002 `MVP-REQ-065/066`（候选且未验证）。
- **接口/行为：**Host 每实例拥有实际 `uim_core_t` 和 runtime；使用 `core.h`/`core_runtime.h` 调用 create/init/open/start/poll/request/response/completion/quiesce/stop/close/destroy；把 Core `next_wake` 通过 HAL-001 arm/rearm 到 SIM-004 scheduler。Host provider mapping 以显式 scenario config 提供；delay/failure 由 DES event 表示；不得读墙钟或 sleep。停止先 quiesce、取消未触发 timer、drain request/result/event；unknown 未静默时保留对象并报告 Busy，不强制销毁。
- **真实依赖：**切片1+2、现有 CORE-007/SIM-004/HAL-001；HAL-002 正式 CORE-007/SIM-004/GATE-M0 依赖保持。CORE-008/CAP-001/HAL-003 仅在要求自动发现时加入后续范围。
- **最大精确路径：**`platforms/simulation/runtime_host.hpp`; `platforms/simulation/runtime_host.cpp`; `platforms/simulation/virtual_temperature_provider.hpp`; `platforms/simulation/virtual_temperature_provider.cpp`; `platforms/simulation/CMakeLists.txt`; `tests/platforms/test_simulation_runtime_host.cpp`; `tests/platforms/CMakeLists.txt`。根 CMake 主线已注册这些子目录，候选无须修改根 `CMakeLists.txt`。
- **资源/生命周期：**Host Core 实例数固定且有界；每实例独立 Core allocator budget/runtime/operation IDs/Provider map/wake token；共享一个 DES time domain+epoch；HAL 的 wake slot 按 Core ID 唯一；Provider request/result bytes 有限并按值复制；Host 只在 Operation 未静默时保留 handle/runtime。
- **验收：**C++ Host 仅 include 公共 Core 头；一个实际 Core 完整虚拟采样；provider delay/failure/duplicate/late/silent；Operation 终态与结果读取；所有队列/预算耗尽；domain/epoch 错误；两个 Core 不串请求/句柄/结果/wake；quiesce/drain/stop/destroy 和未知未决时 Busy；固定 seed/input 重复字节一致。strict C11/C++17、全 Core/SIM/HAL regression、Debug/ASan/LSan/UBSan。
- **ABI/模块影响：**Simulator 通过新 public ABI，不 include Core 私有头。虚拟 Provider 是 Simulator 侧真实产品实现，确定性响应 scenario 数据；不复用 `uim_s1_*` ABI，也不宣称 SENSOR-001/环境真值/物理传感器验收。
- **风险/评审：**实际 link 需要保证 Host 编译边界；HAL wake token、Core request sequence、DES delta 和 shutdown 的因果顺序是主要风险。独立设计评审通过；GATE-M0、正式任务 DAG 及授权边界未扩大。该结论不代表实现审查。

## 5. 端到端验收方案

产品集成切片完成后，同一验收程序包含真实 C11 Core 库、真实 C++17 Runtime Host、真实 Timer/Operation/Poll、DES 和 HAL-001。除独立 Core API 组件测试外，不 mock Core，不通过私有头注入 Operation/Tick。

1. **单 Core 基线：**固定 epoch、起始时间、周期和虚拟温度输入；逐个 DES deadline 触发真实 Core Poll；Timer 到期产生唯一 Provider request；Host 调用 virtual temperature Provider；Core 产生完成并复制结果；Host 消费后下一 sample 按固定延迟 deadline 发生。检查 event/operation/wake 时序。
2. **Provider 行为：**即时、延迟、failure、明确 cancellation ack、重复响应、timeout→unknown→迟到唯一 response、一直静默。重复响应必须无副作用；unknown 资源保留，直到 Provider 证明静默/完成；静默未解决时 stop/close 返回 Busy。
3. **资源与背压：**单 source 单 inflight；小 Operation/completion/request/result/payload/budget/scheduler capacities；满载时状态/触发保留，释放后继续；不丢不重；上限/序号/generation/`uint64_t` 加法边界精确。
4. **时间与确定性：**正确 domain/epoch、同刻请求稳定顺序；domain/epoch mismatch、uncertainty!=0、时钟回退及 past deadline 拒绝不变更输出/状态；相同 Core config、Provider 输入、事件序列多次运行比较结果字节。
5. **多实例/生命周期：**两个真实 Core 共享 DES 但独立句柄、请求、结果、wake；请求不会路由到另一 provider；Core destroy 在 runtime/unknown/inflight 时 BUSY； quiesce + 完整 drain 后顺序 stop/close/destroy，无泄漏。
6. **ABI/build：**C11 和 C++17 compile/link/offsetof 固定布局探针；Host target 不具备 Core 内部 include path；严格 warning-as-error Core/SIM/Host；完整现有回归、Debug、ASan/LSan、UBSan；精确 Head CI/独立评审。测试通过只证明该实现提交，不标记候选 formal TC 为 PASS/ACCEPTED。

## 6. 设计切片顺序和阶段授权建议

建议未来单独授权 **3 个独立产品 PR**，顺序为 Core Runtime ABI/Operation bridge → Core periodic producer → HAL-002 Runtime Host/virtual temperature Provider。以新授权生效后 **14 个自然日或 3 个产品 PR，孰先结束**；开始时计数 0/3。此设计顺序是集成安排，不建立正式 DAG 边。CORE-008/CAP-001 不自动纳入授权；若后续要求自动发现或 Provider replacement，应单独细化并纳入新的明确授权方案。

当期 5/6 M1 产品 PR 批次到期时间 `2026-12-27T05:47:25Z` 保持不变，剩余 slot 不用于这三项；新周期只能从维护者明确批准时开始。本提案不续期、不扩写权限。

## 7. 需维护者集中决定

1. 接受显式 Provider endpoint 的单设备闭环不依赖 CORE-008/CAP-001/自动发现；还是要求首个样例同时证明 Core Provider Registry/Capability 实例？建议先采用显式 endpoint，以避免提前实现发现与 Manifest。
2. 公共 ABI 是否接受一个 `core_runtime.h` 作为 additive v1 边界，并通过 provider request/response/result APIs 暴露异步交互？建议接受，现有 `core.h` ABI 完全保持。
3. 接受通用 periodic source 的 v1 固定延迟、单 source 单 inflight、result consume 后重新 arm、无 catch-up/no-drop trigger/backpressure 语义？这是最简单有界模型；若产品要求固定频率，应另行指定 missed tick 是 coalesce 还是逐次补发。
4. 允许三个独立切片的实施授权计划（各自精确路径见上），新阶段为 14 天或 3 个产品 PR，孰先结束；新授权从维护者明确生效时起算，不承接当前剩余 1/6。

正式 GATE-M0、任务 DAG、REQ/TC、任务状态和 M0/M1 验收在任何候选决策后仍由其既有权威流程处理；此 PR 不修改这些资产。
