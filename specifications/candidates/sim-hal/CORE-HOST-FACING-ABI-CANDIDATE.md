# Core Host-Facing C ABI 候选契约

状态：**BLOCKED_ON_API_COMPLETENESS**，仅供维护者设计决策与评审。用户已选择稳定、最小的公共 C ABI 作为 Runtime Host 与 Device Core 的长期边界；本文件中的具体 API、路径和验收仍未获批准，不授予产品实现授权。CORE-007 的私有 Poll 契约与实现保持不变。

## 1. 目标与来源

HAL-002 (`MVP-REQ-065/066`, `TC-CAND-065/066`) 需要在仿真 Host 中创建和配置 Core、驱动 Poll/唤醒期限，并消费 Core Event 与 Operation completion。当前 `include/uim/core.h` 只公开 Core 对象创建/生命周期；Timer、Event Queue、Operation manager assembly 与 `uim_core_poll_step` 均是 Core 私有接口。让 Simulator include `core/runtime/*_internal.h` 会把内部结构泄漏到跨层边界。

目标是在新增、受版本约束的 C API 中把 manager assembly 保留为 Core-owned 资源，使 Host 只依赖公共头文件和导出函数。该接口不实现真实 HAL、硬件访问、线程、worker、sleep 或 Host 内部所有权转移。正式 HAL-002 任务的 GATE-M0 依赖与 BLOCKED 状态不变。

## 2. 候选公共接口

新增独立头文件 `include/uim/core_runtime.h`，保持现有 `include/uim/core.h` 结构体、函数签名和符号不变。头文件只含 C 类型并使用 `extern "C"`；不公开内部 manager、handle、pool 或 C++ 类型。

拟公开的最小函数组：

```c
uint32_t uim_core_runtime_abi_version(void);
uim_status_t uim_core_runtime_open(
    uim_core_t *core,
    const uim_core_runtime_config_v1_t *config,
    uim_core_runtime_t **out_runtime);
uim_status_t uim_core_runtime_poll(
    uim_core_runtime_t *runtime,
    const uim_time_point_v1_t *now,
    uint64_t max_timer_events,
    uim_core_poll_result_v1_t *out_result);
uim_status_t uim_core_runtime_event_pop(
    uim_core_runtime_t *runtime,
    uim_event_view_v1_t *out_event,
    void *payload, uint64_t payload_capacity,
    uint64_t *out_required);
uim_status_t uim_core_runtime_completion_peek(
    const uim_core_runtime_t *runtime,
    uim_completion_view_v1_t *out_completion);
uim_status_t uim_core_runtime_completion_consume(
    uim_core_runtime_t *runtime,
    const uim_operation_id_v1_t *id,
    void *result, uint64_t result_capacity,
    uint64_t *out_required);
uim_status_t uim_core_runtime_quiesce(uim_core_runtime_t *runtime);
uim_status_t uim_core_runtime_cancel_timers(
    uim_core_runtime_t *runtime, uint64_t *out_cancelled);
uim_status_t uim_core_runtime_close(uim_core_runtime_t **inout_runtime);
```

All structs have fixed-width fields, `struct_size`, `abi_version`, and zero-required reserved fields. Capacity and length fields use `uint64_t` at the ABI boundary and are checked before conversion to `size_t`. Opaque operation IDs are `uint64_t opaque[2]`, unrelated to the internal slot/generation representation, nonzero, and valid only for the creating runtime instance. Event type, public terminal-state and error constants are append-only and do not expose internal enum values.

Candidate v1 layouts (field order is ABI-significant):

- `uim_core_runtime_config_v1_t`: `uint32_t struct_size, abi_version; uint64_t flags; uint64_t event_capacity, max_event_payload_bytes, timer_capacity, operation_capacity, completion_capacity, max_request_bytes, max_result_bytes; uint64_t time_domain_id, epoch_id; uint64_t reserved[4]`. All capacities and max sizes are nonzero. A runtime with no Timer/Operation use may choose the minimum capacity of one; zero does not mean unbounded or disabled.
- `uim_time_point_v1_t`: `uint32_t struct_size, abi_version; uint64_t time_domain_id, epoch_id, nanoseconds, uncertainty_ns; uint64_t reserved[2]`.
- `uim_core_poll_result_v1_t`: `uint32_t struct_size, abi_version, flags; int32_t status; uint64_t timers_enqueued; uim_time_point_v1_t next_wake; uint64_t reserved[2]`. `UIM_CORE_POLL_IMMEDIATE_WORK=0x1`, `UIM_CORE_POLL_NEXT_WAKE_VALID=0x2`, and the complete v1 mask is `0x3`; unknown bits are rejected with `UIM_ERR_INVALID_ARGUMENT` and leave state/output unchanged. Invalid wake has zero domain/epoch/nanoseconds/uncertainty except its nested struct/version header.
- `uim_event_view_v1_t`: `uint32_t struct_size, abi_version, type, flags; uint64_t sequence, payload_size; uint64_t reserved[2]`.
- `uim_operation_id_v1_t`: `uint64_t opaque[2]`.
- `uim_completion_view_v1_t`: `uint32_t struct_size, abi_version, terminal_state, result_code; uim_operation_id_v1_t id; uint64_t completion_sequence, result_size; uint64_t reserved[2]`. Public terminal states are `SUCCEEDED=1`, `FAILED=2`, `CANCELLED=3`, and `OUTCOME_UNKNOWN=4`; zero and other values are invalid.

`UIM_CORE_RUNTIME_ABI_VERSION_1` is `UINT32_C(0x00010000)` and `uim_core_runtime_abi_version()` returns it. Config `flags`, event-view `flags`, and every reserved field must be zero; unknown/nonzero v1 bits are rejected with `UIM_ERR_INVALID_ARGUMENT`. `uim_core_runtime_config_v1_t` supplies finite, nonzero capacities for event count/payload bytes, Timer count, Operation count, completion count, maximum Operation request/result bytes, plus nonzero `time_domain_id` and `epoch_id`. Capacities are fixed for the runtime lifetime and charged to the existing Core allocator budget; there is no implicit growth. The new header defines exact append-only `uim_status_t` values without editing `core.h`: `UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH=9`, `UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION=10`, `UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL=11`, `UIM_CORE_RUNTIME_ERR_EMPTY=12`, `UIM_CORE_RUNTIME_ERR_EXHAUSTED=13`, `UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH=14`, `UIM_CORE_RUNTIME_ERR_QUEUE_FULL=15`, and `UIM_CORE_RUNTIME_ERR_CONFIG_MISMATCH=16` (each defined with `INT32_C`). Existing status values 0–8 are untouched.

`uim_time_point_v1_t` carries the domain, epoch, absolute nanoseconds and `uncertainty_ns`; v1 accepts only zero uncertainty. Poll results return an absolute wake deadline with the same domain and epoch. Existing `uim_core_abi_version()` and v1 symbols retain their current meaning.

## 3. Key behavior semantics

### Core-owned assembly and lifecycle

- `uim_core_runtime_open` is permitted after `uim_core_init` has reached READY and before `uim_core_start`; at most one runtime assembly may be attached to a Core. Core continues owning all manager memory through its allocator and instance budget.
- Open validates the complete config before allocation. It constructs Handle Registry, Event Queue, Timer Manager and Operation Manager transactionally. For any ordinary validation, budget or allocation failure, already-created managers close in reverse order, `out_runtime` remains null, the Core remains READY, and no partially attached runtime is observable. If an invariant failure makes reverse rollback itself fail, return INTERNAL with a faulted runtime handle in `out_runtime` so the caller can explicitly retry close; the faulted handle permits only `uim_core_runtime_close` retries, while Poll/read/quiesce return INVALID_STATE and Core start/destroy remain blocked until recovery succeeds.
- `uim_core_start` remains source/behavior compatible for callers that do not use this API. Runtime Poll requires its Core to be RUNNING.
- Every call is externally serialized per Core and non-reentrant. Borrowed Core/runtime references must outlive calls. The ABI is not thread-safe.

### Poll and wake time

- Poll rejects a null/incorrect struct, zero budget, mismatched `time_domain_id`/`epoch_id`, nonzero `uncertainty_ns`, or a time earlier than the prior accepted Poll without modifying runtime state or output.
- For preflight rejection, the function returns the error and leaves `out_result` untouched. Once preflight succeeds, it writes `out_result.status` exactly once and returns the same status value; queue-full/partial-progress and other runtime errors are represented identically in both places. Mapping is fixed: `UIM_POLL_OK→UIM_OK`, `INVALID→UIM_ERR_INVALID_ARGUMENT`, `OWNER_MISMATCH→UIM_CORE_RUNTIME_ERR_OWNER_MISMATCH`, `CLOCK_REGRESSION→..._CLOCK_REGRESSION`, `QUEUE_FULL→..._QUEUE_FULL`, `QUEUE_EXHAUSTED→..._EXHAUSTED`, `CONFIG_MISMATCH→..._CONFIG_MISMATCH`, `BUDGET_EXCEEDED→UIM_ERR_BUDGET_EXCEEDED`, and `INTERNAL→UIM_ERR_INTERNAL`.
- Time is unsigned nanoseconds in `[0, UINT64_MAX]`, absolute since the supplied epoch. The Host owns the domain and epoch identifiers and must use one domain/epoch for all Core instances sharing a clock. A new reset/replay run uses a new epoch; values from distinct domain/epoch pairs are incomparable.
- The runtime does not read a wall clock or advance the Host clock. `uncertainty_ns` is fixed at zero: it means exact within this logical virtual-time model, not physical-clock accuracy. An adapter with uncertain physical time must map it under a separate policy before calling this ABI.
- Poll remains bounded by `max_timer_events` and configured Timer capacity. Its next-wake value is an absolute deadline in the same domain/epoch. Timer queue-full partial progress and Core-007 error mapping follow the private CORE-007 contract; the public wrapper does not reinterpret errors or consume work.

### Event and Operation notification ownership

- Event pop returns `UIM_CORE_RUNTIME_ERR_EMPTY` with all output arguments unchanged when no event exists. On insufficient capacity it returns `..._BUFFER_TOO_SMALL`, writes only `out_required`, and leaves the event/output view queued and unchanged. On success it copies one FIFO event and payload, writes view/required, then consumes exactly that event. Poll never pops it.
- Completion peek returns `..._EMPTY` and leaves output unchanged if none exists; otherwise it is observational and returns the same FIFO completion until consumed. Completion consume copies the terminal result and atomically acknowledges/releases that completion only when output capacity is sufficient. An undersized buffer returns `..._BUFFER_TOO_SMALL`, writes only `out_required`, and leaves completion/result ownership unchanged. The result bytes are copied; ownership remains Core-side until successful consume.
- An invalid/stale operation ID is rejected. IDs are opaque, instance-scoped, and cannot be used across runtimes. Event and completion queues have separate orderings; the ABI does not promise a cross-queue total order.

### Stop, drain, close, and failure recovery

- Quiesce is idempotent: it prevents new runtime work and Timer scheduling but leaves existing Events and Operation results readable. It does not claim cancellation of an Operation, discard a queued Event/completion, or fabricate a terminal result.
- After quiesce, `cancel_timers` cancels remaining active Timer registrations in a bounded walk and reports the exact count; Events already enqueued remain queued for consumption. Repeating it returns zero and changes nothing.
- The Host may continue Poll/read/consume while the Core is RUNNING and runtime is QUIESCING. Once active Operations have reached terminal state and events/completions have been consumed, the Host calls existing `uim_core_request_stop`, then closes the runtime.
- Lifecycle state matrix: Core must be READY to open; Poll requires RUNNING and runtime OPEN/QUIESCING; event/completion reads and timer cancellation remain legal while QUIESCING; close requires QUIESCING, a non-RUNNING Core (READY before start or STOPPED after run), no active Timer/Operation, no queued Event/completion, and no unconsumed result. If any close precondition fails, return BUSY and preserve the complete runtime assembly. Close preflights all managers before releasing any, then detaches them atomically; the caller may then call existing `uim_core_destroy`.
- `uim_core_destroy` while a runtime assembly remains open returns BUSY and leaves the Core pointer valid. Manager close failures during open rollback are reported as INTERNAL and retain enough state for explicit recovery; they never silently leak a detached partial assembly.

## 4. Resource and ABI compatibility rules

- Every configured capacity and size is finite. Checked multiplication/addition rejects overflow before allocation; allocation failure or Core budget exhaustion is explicit. No new thread, lock, callback, unbounded queue, hidden heap growth, or allocator bypass is permitted.
- ABI additions are additive. Existing `uim_core_t` remains opaque; public `uim_core_config_v1_t` and allocator v1 layouts do not change. C/C++ callers may continue using existing API without opening a runtime.
- Each new public struct checks exact v1 size, version, and reserved zeros. A future incompatible layout or behavior uses new v2 types/symbols; v1 symbols and semantics remain available. No C++ exception, STL type, `size_t`, `bool`, or compiler-specific layout crosses the boundary.
- New status values, if required, are appended without renumbering existing status constants. The ABI does not promise binary compatibility between different architectures with different endianness; serialized time/IDs are not wire formats.

## 5. Candidate implementation paths

For a separately approved Core ABI implementation slice, the maximum proposed paths are:

- `include/uim/core_runtime.h`
- `core/runtime/core_runtime_internal.h`
- `core/runtime/core_runtime.c`
- `core/runtime/device_internal.h`
- `core/runtime/device.c`
- `core/runtime/handle_internal.h`
- `core/runtime/handle.c`
- `core/runtime/event_queue_internal.h`
- `core/runtime/event_queue.c`
- `core/runtime/timer_internal.h`
- `core/runtime/timer.c`
- `core/runtime/operation_internal.h`
- `core/runtime/operation.c`
- `core/CMakeLists.txt`
- `tests/core/test_core_runtime.c`
- `tests/core/test_core_runtime_abi.c`
- `tests/core/test_core_runtime_abi.cpp`
- `tests/core/CMakeLists.txt`

HAL-002 implementation remains a separate product slice limited to its approved `platforms/simulation/**` paths plus its own tests and required CMake registration. Simulator must compile and link using only `include/uim/core.h` and `include/uim/core_runtime.h`; any `core/runtime/*_internal.h` include from outside Core is a failing boundary test.

## 6. Executable acceptance design

- C11 and C++17 header/link probes; compile-time size/alignment/offset assertions for v1 structs; legacy Core ABI tests remain unchanged and pass.
- Invalid version/size/reserved fields, null pointers, output-not-empty, zero or maximum capacities, `SIZE_MAX` conversion, arithmetic overflow and budget exhaustion return exact errors without partial attachment or output mutation; ordinary rollback allows a clean retry.
- Inject failure at each manager allocation/open step; verify reverse rollback, unchanged Core READY state, no live pool/object leak, and successful retry.
- Reject second runtime open; reject Core destruction while runtime is open; successful close detaches before Core destroy.
- Verify same-domain/epoch poll accepted, domain mismatch and epoch mismatch rejected without output/state changes, monotonic time enforcement, same-time Poll, `UINT64_MAX` deadline behavior, and no wall-clock dependency.
- Verify Poll work budget, queue-full partial count, wake deadline domain/epoch, and that Poll never consumes Events or completions.
- Verify Event FIFO and payload-size probe: too-small buffer preserves the front event, sufficient buffer pops exactly once.
- Verify completion peek stability, result-size probe preserves notification/result, successful consume copies bytes then acknowledges/releases once, repeated/stale ID rejection, and separate Event/Operation FIFO behavior.
- Verify quiesce idempotence, no new internal Timer/Operation work accepted, timer cancellation count/idempotence, already-enqueued Event retention, Operation results not fabricated, close BUSY without partial teardown, and final close/destroy after drain. Verify rollback-invariant failure returns a recoverable faulted runtime handle.
- Build Core strict C11 with warnings-as-errors; Core Debug, ASan/LSan and UBSan; existing Core regressions; independent review; CI on exact PR head.
- A HAL-002 integration test must prove a C++ Host can create/start/poll/read/drain/stop/destroy a Core using only public headers and exported symbols, with exact virtual time and no private-header dependency.

## 7. Dependencies, unresolved design risk, and authorization boundary

Formal HAL-002 dependencies remain CORE-007, SIM-004 and GATE-M0. CORE-007 remains private; this proposal adds an independent public wrapper and does not edit its contract. HAL-002 stays BLOCKED until this candidate is reviewed and the exact ABI contract, paths, tests and implementation scope receive separate approval. The present candidate does not authorize changing `include/uim/core.h`, implementing this ABI, changing formal REQ/TC/task state, removing GATE-M0, or implementing HAL-002.

**API-completeness blocker:** this candidate exposes Poll and consumption but no public producer API for scheduling a Timer or submitting/completing an Operation. Current Core has no already-approved public producer feature that a C++ Runtime Host can exercise. Consequently the proposed HAL-002 end-to-end acceptance (“Timer deadline drives Poll; Event/Operation completion is consumed”) cannot be met through public ABI alone today. Do not use private-header test injection or a fake Core to claim that integration. Maintainer must choose whether a separately contracted minimal public Timer/Operation producer surface belongs in the Host ABI, or whether HAL-002 remains blocked until a real Core product slice supplies these producers. Recommendation: keep this C ABI minimal and defer HAL-002 implementation until the producer behavior has an approved product contract; do not add generic producer functions without requirements.

The quiesce policy proposed here rejects new internal work, explicitly cancels active timers, preserves already-enqueued Events/results, and requires Operations to reach terminal state before close. If product requirements need cancellation results for in-flight Operations, specify that separately; close must not silently mark them cancelled.
