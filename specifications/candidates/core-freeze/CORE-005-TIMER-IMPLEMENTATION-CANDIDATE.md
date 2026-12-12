# CORE-005 Timer Manager：独立实施契约候选

状态：设计准备稿，待维护者批准；不是冻结接口、任务定义或代码授权。基线：UIM main `eae23cb207a3c7135f5ec57bbc1ed3a3cdf4a79e`，产品源含 CORE-003/004。本文只建议 CORE-005 单批私有组件；不修改正式任务 YAML、DAG、REQ/TC、ABI 或 GATE-M0/M1。

## 1. 目标、来源和边界

目标是在单个 Core owner 的预算内管理有限数量的一次性/周期性 timer，以调用方传入的单调时间推进到期，并将到期通知写入现有私有 FIFO。Timer Manager 不读取系统时钟、不 sleep、不拥有线程，不执行 callback，不接入 HAL、Poll、DES 或 Operation。

来源及其状态：`UIM-ENG-CORE-005` 仅给出 Timer Manager、依赖 CORE-004 与 GATE-M0、`core/runtime/**` 候选写范围；其 `requirement_refs` 和 `test_refs` 为空，仍 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`。M1-contract-groups §2.1、§2.2、§2.4 为候选设计，规定设备单调时间、溢出明确处理、取消只阻止未派发事件、有界处理及下一唤醒语义；不构成冻结要求。DAG 将 CORE-005 列为 CORE-007、RES-002 的前置；不因此新增依赖或宣称满足 REQ-004。

## 2. 推荐私有接口草案

精确类型/错误值在批准后定稿；不向 `include/uim/core.h` 暴露符号。`uim_timer_time_t` 候选为非负 `uint64_t` 纳秒，由运行宿主每次调用 collect 时注入 `now_ns`。同一 manager 生命周期内值必须来自同一单调时钟域/epoch、不得倒退；跨域映射归后续 HAL-001/Host。测试通过逐次传入虚拟 now 驱动，不提供全局可变测试时钟。

接口输出规则：所有 out pointers 均必需。open 仅在 out 非空时先置 `*out=NULL`，其余失败保持 NULL。schedule 在确认所有参数合法后才可能写 handle；任何失败保持 handle 原值。collect 先验证所有输出指针和 manager；参数错误或 clock regression 时所有输出保持原值且不改 timer/watermark。已 poisoned manager 后续 collect 返回对应 `CONFIG_MISMATCH`/`QUEUE_EXHAUSTED`，所有输出保持原值，不自动重试；只允许 cancel/close。有效调用（`max_events>0`）写已成功入队数、immediate-work 和 next-wake；部分 QUEUE_FULL 也返回 `out_enqueued=k`、`out_immediate_work=1`、`out_next_wake_valid=1` 且 `out_next_wake_ns=now_ns`，表示需立即重试。达到 max_events 后若仍有 due 项同样提示 now；否则返回最早未来期限或 valid=0。`max_events==0` 仅写当前唤醒视图、不推进 watermark、不推送；若此刻有 due 项，报告 immediate/now。

```c
uim_timer_status_t uim_timer_manager_open(uim_core_t *owner,
    uim_handle_registry_t *handles, uim_event_queue_t *events,
    size_t capacity, size_t max_user_payload_bytes,
    uim_timer_manager_t **out);
uim_timer_status_t uim_timer_schedule(uim_timer_manager_t *,
    uint64_t now_ns, uint64_t first_deadline_ns, uint64_t period_ns,
    uint32_t event_type, const void *payload, size_t payload_size,
    uim_timer_handle_t *out);
uim_timer_status_t uim_timer_cancel(uim_timer_manager_t *,
    uim_timer_handle_t);
uim_timer_status_t uim_timer_collect_due(uim_timer_manager_t *,
    uint64_t now_ns, size_t max_events, size_t *out_enqueued,
    int *out_immediate_work, int *out_next_wake_valid,
    uint64_t *out_next_wake_ns);
uim_timer_status_t uim_timer_manager_close(uim_timer_manager_t **);
```

上述 `uim_handle_registry_t`/`uim_event_queue_t` 为现有 CORE-003/004 内部类型。Manager 不拥有这两个组件，close 前须无存活 timer；owner、registry、queue 的生命周期必须包围 Manager 生命周期。Timer handle 使用现有 `{instance_domain, slot, generation}` 机制，不暴露对象地址。Payload 在 schedule 时复制到 Manager 固定预算存储；到期时以队列字节副本发布 `{timer handle, expiration ordinal, user payload}`。envelope 固定为36字节紧凑编码：domain uint64、slot uint32、generation uint64、ordinal uint64、user_payload_size uint64，所有整数小端编码；不复制C结构体、不含padding。其后紧跟原始payload字节。不存借用指针。Open 声明 user payload 上限；调用者必须在 open 前确保该 queue 的 `max_payload_bytes >= 36 + max_user_payload_bytes`（checked arithmetic），这是不能由 opaque queue handle 自行核验的显式配置前置条件，违规属调用方配置错误。Timer schedule 将按声明的 user 上限拒绝过大 payload；若错误 queue 配置导致 push 返回 `TOO_LARGE`，不丢 timer，Manager 进入 poisoned 配置错误态并返回 `CONFIG_MISMATCH`；之后禁止 schedule/collect，仅允许 cancel/close。调用方须 cancel 剩余 timer 后关闭并用匹配的 queue 重建；这不是可重试工作。

## 3. 行为语义建议

- `period_ns == 0` 表示一次性；大于零表示周期 timer。初次 deadline 必须 `>= now_ns`；小于 now 拒绝，不默默立即触发。零期限合法，可由 collect 触发。
- 每个 manager 绑定调用方选定的单调 clock/epoch；组件不读取或验证宿主 clock identity，宿主须保证所有 schedule/collect 的 now 属于同一域/epoch。Manager 维护 `last_observed_now`：首次成功 schedule/collect 建立值，此后较小 now 拒绝且不改状态；schedule 在成功后推进；有效 collect 且 max_events>0 时无论成功、无到期项、部分 QUEUE_FULL 或带部分推送的任一poison错误都推进；max_events=0 纯查询不推进。deadline 必须不小于该次 now，陈旧 now 不能排入相对 manager 已过期的 timer。cancel 不涉及时间。测试以独立 manager + 显式 now 注入虚拟时钟，无全局可变测试时钟。
- 所有 deadline/period 加法使用 checked arithmetic；无法表示下一次 deadline 时，当前到期通知仍可成功入队，timer 转为明确 `EXHAUSTED` 并释放其未来排期资源；绝不回绕。
- 定时顺序按 `(deadline_ns, schedule_sequence)` 稳定排序；序号从1开始，UINT64_MAX可分配一次，随后返回 EXHAUSTED，不回绕、不复用取消项序号；测试专用 hook 仅可前移空 manager 的序号且不进入生产库。存储可线性扫描固定容量以避免动态 heap；容量由配置固定，CPU 上界 O(capacity × max_events)。
- 周期采用固定频率：下一 deadline 从前一理论 deadline 加 period，而非从实际处理时刻 now 加 period，避免累积漂移。每个 timer 的 expiration ordinal 从1开始，UINT64_MAX可成功入队一次，之后该 timer 退休并释放 slot；队列满时 ordinal不消耗，保持该 MAX expiration待重试。错过多个周期时，每个周期各发一条事件，按原期限顺序补发；`max_events` 限定一次 collect 工作。未处理到期项的 next wake 为 `now_ns` 且 immediate_work=true。此追赶策略可能持续占用预算，是否允许应由批准者确认；替代 coalesce 会丢失 tick 数语义。
- `collect_due` 先验证时间不回退，再按 deadline/sequence 处理 deadline 不晚于 now 的项；`max_events` 为本次成功 push 数上限，0只做只读唤醒查询。有效调用且 max_events>0 时推进 now 水位；参数错误或回退不改输出/水位。若第 k+1 次 push 遇到 QUEUE_FULL，已推入的 k 条不可回滚，返回 `QUEUE_FULL`、`out_enqueued=k`，剩余 due 项保留，immediate_work=true、next_wake=now。达到 max_events 后仍有 due 项时相同提示；否则返回最早未来期限或 valid=0。若遇 `TOO_LARGE` 配置错误，已成功项仍保留并报告 k，manager 进入 POISONED_CONFIG，immediate_work=false、next_wake_valid=false；禁止自动重试，只可 cancel/close/reopen。底层 queue 返回 EXHAUSTED 时，已成功项仍保留并报告 k，manager 进入 POISONED_QUEUE，返回 `QUEUE_EXHAUSTED`，immediate_work=false、next_wake_valid=false；CORE-004 sequence 耗尽后不能恢复 push，剩余 due timer 只能 cancel 后 close/reopen。失败项 ordinal/deadline不推进。
- 若周期下一期限 checked-add 溢出，刚成功入队的最后一条通知保留，timer 退休并释放 handle/slot；若 push 因 queue full 失败则不退休，可 cancel/重试。cancel 未到期 timer 成功后释放 payload/handle/slot；取消过期但未能入队的 timer仍可取消并回收。一次性成功入队后自动释放 timer 句柄及 slot；事件仅携带已复制的 timer token/ordinal，不可解引用失效 timer token。若产品需要消费者后续 cancel 到期通知，则须另批修改此生命周期语义。
- close 在存在 active/due-pending timer 时返回 BUSY、不改输出；调用者须 cancel/drain 后 close。Core STOPPED 不代表 Manager 自动关闭；按现有规则先显式关闭队列和各组件再 destroy Core。
- `next_wake_valid=0` 表示无待处理期限；否则返回最早 deadline。调用者把此逻辑期限适配为 OS/RTC wake 属于 HAL-001/CORE-007 后续，不属本切片，也不承诺设备深睡策略。

## 4. 精确建议写集及排除范围

允许修改（仅在本契约获批后）：

- `core/runtime/timer_internal.h`
- `core/runtime/timer.c`
- `core/CMakeLists.txt`
- `tests/core/test_timer.c`
- `tests/core/CMakeLists.txt`

不允许修改：`include/uim/core.h`、`core/runtime/device.c`、`device_internal.h`、CORE-003/004 文件、正式 `engineering/tasks/**`/REQ/TC/Gate/DAG/source_manifest、HAL/Platform/DES/Simulator/资源能源代码、其他已有实验或组件。若 CMake 实际组织与上述路径不兼容，先暂停并请求范围决定，不扩大路径。

## 5. 资源、安全与兼容

固定容量 entries、payload bytes、排期序号和 pool overhead 全部 checked arithmetic，使用 `uim_pool_open/take/release/close` 计入同一 owner budget；不在 schedule/cancel/collect 动态分配。打开失败回滚成对释放；close preflight 失败不得部分释放。容量满、budget exhausted、allocator 错误和算术溢出均显式返回且保持调用方输出/状态规则。所有 API 同实例外部串行、不重入；没有并发 ISR/外部 producer 保证。组件只依赖 Core memory、Handle、Queue，不变更 ABI，也不修改 Core 同步生命周期。

## 6. 可执行测试及候选验收

独立 `test_timer` CTest 必须在空收集时报错。Debug strict C11、ASan+LeakSanitizer、UBSan 以及既有 Core/handle/queue/C/C++ ABI 回归均须在精确 PR Head 通过；保存输入 SHA、命令、退出码和原始日志。

1. capacity Q/Q+1、所有 slot 用尽、句柄跨 registry/旧 generation 拒绝、slot/sequence 到 UINT64_MAX 的不回绕与耗尽路径。
2. deadline==now、未来 deadline、now 回退、past deadline 拒绝；checked `deadline+period` 精确到 UINT64_MAX、超界；同期限按 schedule 次序稳定。
3. 一次性触发只入队一次并回收；周期固定频率、不漂移、跨多个 period 逐个追赶；expiration ordinal 从1到UINT64_MAX只发各一次后退休，queue full 不消耗 ordinal；max_events=0 只读不修改；不承诺跨 timer 公平性；预算调用后立即工作和 next-wake 正确。
4. 队列满时状态/ordinal/deadline 不变、FIFO 原内容不被覆盖、唤醒为立即重试；释放容量后恰好投递；payload 值拷贝并能在调用者修改/释放原 buffer 后读取；检查36字节字段按 little-endian 编码且没有padding/未初始化字节。
5. 未到期 cancel、due-but-not-enqueued cancel、已入队 TOO_LATE、一次性完成及周期溢出退休后 stale handle 拒绝；Manager close BUSY 及 cancel 后关闭；STOPPED 下 drain/close/destroy 顺序。
6. 将底层 queue sequence 推至 UINT64_MAX：最后一次 Timer event push 成功，下一次 collect 收到 EXHAUSTED 后 poisoning、无唤醒且due项保留供cancel；后续collect返回QUEUE_EXHAUSTED且输出不变，cancel/close可完成。
7. exact/one-byte-short owner budget、共享预算、多实例隔离、错误/错位 allocator 配对释放与高水位、无泄漏；生产库不包含 test-only 符号。

## 7. 依赖、门禁和实施授权边界

实现前必须另行批准本文对应的具体接口/语义/测试与五条精确路径。既有阶段 L-A 仅允许其明确范围内执行，不替代此切片 L-B。正式任务仍依赖 CORE-004 和 GATE-M0；CORE-004 已完成，但 GATE-M0 未通过，DAG 保持原状。批准者须明确是否授权仅按现存 M1 L-A 局部例外实施、同时保留正式 GATE-M0 边与完整 M0/M1 未验收；若不批准该局部执行边界，本组件不得开工。批准不生成 lease/fencing，不改正式任务状态，不代表 REQ/TC/M0/M1 验收。

## 8. 风险和需决策项

主要风险为周期 catch-up 挤占有限 poll 预算、queue-full 长期阻塞、组件间 handle capacity 争用、重复间隔加法溢出及未来 HAL 时钟域未定义。推荐本候选固定容量、stable sequence、固定频率逐 tick catch-up、满队列不丢 deadline 并提示立即重试、caller-supplied monotonic time。批准时需确认：catch-up 是否逐 tick且无公平性承诺；payload 是否必须；一次性 timer 入队后立即释放其 handle 是否可接受；CORE-005 是否只产出逻辑 next wake 而不接 HAL；queue envelope/payload 上限作为调用方 open 前置条件是否可接受；局部 GATE-M0 例外能否用于该批。
