# CORE-003 / CORE-004 安全句柄与有界事件队列集中审批候选

状态：**契约及 CORE-003/004 两个独立 L-B 写入范围已由维护者批准；正式任务状态与完整 M0 门禁保持原值。**

维护者于 2026-12-03 批准本文件 §2–§6，批准时的 PR #32 Head 为 `9a69a6ea29f1c8aaca96c31d870c85ad64e0ac93`，该版本文件 SHA-256 为 `3e9f156f5c05c43c794231ff58838fe88c6266422793e9c9b04f6421ca9e8a15`。同一决议分别批准 §5 所列 CORE-003 与 CORE-004 精确产品写入范围及阶段内 L-B 执行，不要求两批之间重复申请相同授权。当前版本只刷新 CORE-002 集成后的事实状态，并登记该既有批准；不改变已批准的契约语义或范围。

当前候选基于 `origin/main=835d89e52097f89652c1e0182c53e277a49f33a4`（CORE-002 PR #31 squash merge）。PR #31 的完整 push run `47132031267`（Linux、产品批次、ASan、UBSan、macOS）全部通过；同一 Head 的 PR run `47132045844` 除 macOS job cancelled 外其余检查通过。完整成功 run 与取消 run 的结果分别保留，不把取消描述为通过。CORE-003/004 正式任务状态仍为 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`，且 DAG 仍依赖 CORE-002 与 GATE-M0；本实施批准不把完整 Gate 标记为通过。本文不修改正式任务 YAML、REQ/TC、任务 DAG、公共 ABI、GATE-M0/M1/L-C 或 M0 验收状态。

## 1. 当前证据和边界

- `engineering/tasks/M1/UIM-ENG-CORE-003.yaml` 与 `UIM-ENG-CORE-004.yaml` 均依赖 CORE-002 和 GATE-M0，当前均为 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`，且 `requirement_refs`、`test_refs` 为空。
- CORE-002 的获批产品切片使用每实例 allocator 预算和固定容量私有池，已在 main 的 `835d89e52097f89652c1e0182c53e277a49f33a4` 合并。PR #31 真实 Linux/macOS 与 sanitizer 证据记录于 PR 和该批验证档案；这些结果只证明该 Head 上的测试，不替代完整 M0/M1 验收。
- 本候选复用 `uim_allocator_v1_t`、既有 status 与 C11 基线。推荐两项首片均为 `core/runtime` 私有原语，不改 `include/uim/core.h`，不新增公共错误码，不暴露真实 Core 裸指针。
- 生命周期裸指针 `uim_core_t *` 的悬空指针行为不由此追溯改变。句柄只保护通过新私有注册表管理的子对象引用，不是设备身份、认证凭证或安全主体。
- 既有 DAG 保持不变：CORE-003 与 CORE-004 各自依赖 CORE-002 和 GATE-M0，二者均为 CORE-006 的前置。为避免同时改构建清单，建议分两个小 PR 顺序集成；这只是集成安排，不新增 DAG 依赖。

## 2. CORE-003：进程内实例域及槽位 generation 句柄

### 2.1 推荐契约

句柄是私有值类型，由 `(instance_domain:uint64_t, slot:uint32_t, generation:uint64_t)` 组成；不包含对象地址。slot 范围为 `[0, capacity)`，capacity 必须不大于 `UINT32_MAX`。0 值域、无效槽和 generation 0 保留为无效值。

每个 registry 的 `instance_domain` 由进程内单调、不回绕的 C11 原子计数器分配。ID 只用于区分本进程内仍有效或曾有效的 registry；它不是随机数、跨进程身份或持久化 token。计数器耗尽时后续 registry 创建失败，不回绕、不复用 ID。进程重启、fork 后的句柄均不可持久化或转交使用。

建议私有接口形状（命名仍为候选，不是冻结 API）：

```c
typedef struct uim_handle_registry uim_handle_registry_t;
typedef struct uim_handle {
  uint64_t instance_domain;
  uint32_t slot;
  uint64_t generation;
} uim_handle_t;

uim_handle_status_t uim_handle_registry_open(
    uim_core_t *owner, size_t capacity,
    uim_handle_registry_t **out_registry);
uim_handle_status_t uim_handle_bind(
    uim_handle_registry_t *registry, void *object, uim_handle_t *out_handle);
uim_handle_status_t uim_handle_resolve(
    const uim_handle_registry_t *registry, uim_handle_t handle,
    void **out_borrowed_object);
uim_handle_status_t uim_handle_release(
    uim_handle_registry_t *registry, uim_handle_t handle,
    void **out_released_object);
uim_handle_status_t uim_handle_registry_close(
    uim_handle_registry_t **inout_registry);
```

以上类型和状态仅位于私有头文件；`uim_handle_status_t` 不增加 `uim_status_t` 公共值或宏。open 接收 `uim_core_t *owner`，不得单独接收一个可重复消费完整 `instance_budget_bytes` 的 allocator 副本。实际接口可在获批私有契约内调整名称。

绑定时只把对象指针保存在 registry 槽中；句柄不携带该指针。`resolve` 依次验证 registry 域、槽范围、已分配标志和 generation，完整匹配后才输出借用对象指针。失败时清空输出且不得访问句柄派生地址。`release` 成功后清空槽、使 generation 递增；若当前 generation 已为 `UINT64_MAX`，该槽永久退休，绝不回绕。对象所有权不转移给 registry：release 把原对象指针交回调用方，调用方负责释放对象。调用方必须保证 bind 的对象在对应 handle 成功 release 前始终存活且地址不变；不得先销毁、移动或复用对象存储。resolve 返回的指针仅为借用指针，其有效期不超过该对象保持存活且 handle 未 release 的区间；registry 不提供跨线程同步或并发生命周期保护。

registry 的一次有界存储由现有 `uim_pool_open(owner, capacity=1, object_size=checked_layout, alignment=_Alignof(max_align_t))` 与 `uim_pool_take` 创建；registry 保存该 pool 句柄。这样 registry 控制块和所有槽位字节由 CORE-002 的同一 `uim_core_t::budget_used` 汇总，不能各自按完整 budget 重复申请。槽布局明确含 `uint64_t generation`（初值 1）、对象指针、自由链/分配状态和退休状态；这些字段都计入 checked layout。空槽可用自由链表；允许 O(1) 槽位分配，查找通过直接槽索引完成。open 在任一步失败须逆序释放/关闭 pool，输出置空。所有 registry 操作由调用方外部串行化；不承诺同一 registry 并发安全。close 无活动句柄时先归还内部 pool object，再 `uim_pool_close`；活动时保持整个 owner budget 与 registry 不变。

- 第 N+1 次 bind 返回内部 `FULL`，不写输出、不改变槽或 generation。
- 无效、伪造、重复释放、跨 registry、陈旧 generation 均返回内部 `INVALID_HANDLE`，不输出对象指针。
- close 时若仍有活动槽，返回 `BUSY`，registry、对象引用及 owner/Core 实例预算保持不变；清空后 close 恰好释放 registry 分配。
- registry 创建失败时 `*out_registry == NULL`。域计数耗尽、容量/布局溢出、allocator 失败均不泄漏部分状态。

### 2.2 CORE-003 验收条件

1. 两个 registry 分别 bind 的 handle 互相 resolve/release 均失败；本 registry handle 成功。
2. 同一槽 release 后复用得到更大的 generation；旧 handle 不能 resolve 或 release 新对象，且不改变新对象内容和预算。
3. 非法域、域 0、槽越界、generation 0、错误 generation、重复释放全部拒绝，输出指针始终为空。
4. generation 设为 `UINT64_MAX` 的测试槽释放后被退休；后续 bind 使用另一可用槽；没有未退休空槽但仍有活动槽时返回 `FULL`，所有槽均退休时返回 `EXHAUSTED`，绝不回绕。
5. 域计数器从测试注入的 `UINT64_MAX-1` 状态开始：最后一个可分配域唯一；再创建失败且无回绕、无泄漏。测试注入只属于内部测试构建，不导出公共接口。
6. 容量 N/N+1、size 算术溢出、预算刚好足够/少一字节、allocator 注入失败及 deallocate 参数完全配对。
7. 活动 handle 时 close 返回 BUSY 且状态不变；释放所有句柄后 close 成功、allocator 预算恢复。
8. 同一测试目标在严格 C11、ASan/LeakSanitizer、UBSan 下运行；现有 C/C++ ABI 测试保持通过。以同一 `uim_core_t` 创建注册表及 CORE-002 已有池，验证它们共同消耗一个 owner budget：超额申请失败且已有注册表与池仍可正常使用；关闭注册表只归还其实际 pool bytes，不重置其他组件的账本。不得依赖 CORE-004 队列测试或实现。
9. 在允许销毁的 owner 状态（测试至少覆盖初始 `CREATED`；不得在 `RUNNING` 状态断言资源占用结果）打开 registry 并 bind 活动对象期间，`uim_core_destroy` 返回 `BUSY`、Core 句柄和 registry/对象仍有效；释放所有 handle、关闭 registry 后方可销毁 Core。随后创建新的 Core 和 registry，验证新 registry 域不同，前一 Core 的旧句柄被拒绝，即使 slot 与 generation 数值重合。

## 3. CORE-004：单实例外部串行的有界 FIFO 事件队列

### 3.1 推荐契约

CORE-004 首片只提供 Core Runtime 可拥有的私有 FIFO 缓冲原语；不接线 Runtime/Poll/DES/HAL，不引入多线程队列、timer、优先级、网络消息或序列化。队列的事件 payload 是字节值拷贝，不保存调用方指针。

建议私有接口形状：

```c
typedef struct uim_event_queue uim_event_queue_t;
typedef enum uim_event_queue_status {
  UIM_EVENT_QUEUE_OK, UIM_EVENT_QUEUE_EMPTY, UIM_EVENT_QUEUE_FULL,
  UIM_EVENT_QUEUE_INVALID, UIM_EVENT_QUEUE_TOO_LARGE,
  UIM_EVENT_QUEUE_TOO_SMALL, UIM_EVENT_QUEUE_EXHAUSTED,
  UIM_EVENT_QUEUE_BUDGET_EXCEEDED, UIM_EVENT_QUEUE_NO_MEMORY,
  UIM_EVENT_QUEUE_OVERFLOW, UIM_EVENT_QUEUE_BUSY
} uim_event_queue_status_t;

typedef struct uim_event_view {
  uint32_t type;
  uint64_t sequence;
  size_t payload_size;
} uim_event_view_t;

uim_event_queue_status_t uim_event_queue_open(
    uim_core_t *owner, size_t capacity,
    size_t max_payload_bytes, uim_event_queue_t **out_queue);
uim_event_queue_status_t uim_event_queue_push(
    uim_event_queue_t *queue, uint32_t type,
    const void *payload, size_t payload_size);
uim_event_queue_status_t uim_event_queue_pop(
    uim_event_queue_t *queue, uim_event_view_t *out_view,
    void *payload_buffer, size_t payload_buffer_size,
    size_t *out_required_payload_size);
uim_event_queue_status_t uim_event_queue_close(
    uim_event_queue_t **inout_queue);
```

这些状态只存在私有头文件。`EMPTY`、`FULL`、`TOO_LARGE`、`TOO_SMALL` 等不增加公共 `uim_status_t` 错误码；未来 Runtime 包装层再按其正式契约映射。open 接收 `uim_core_t *owner`，不接受可重复独立消费完整实例预算的 allocator。

open 的 capacity 必须大于 0；max payload 可以是 0。Queue 的固定布局由 `uim_pool_open(owner, capacity=1, object_size=checked_queue_layout, alignment=_Alignof(max_align_t))` 与 `uim_pool_take` 创建；其队列控制块及 `capacity × (slot header + max_payload_bytes)` 字节由 CORE-002 owner 汇总进同一个 budget。不能让每个队列复制 budget 上限后各自满额分配。所有乘加、对齐和 pool 申请均检查；push/pop 不分配内存。capacity、max payload 是 open 调用方提供的 per-instance 资源参数，不在本候选臆定产品默认数值。close 要先归还内部对象并关闭 pool；非空队列保留 pool，不释放预算。

每队列 sequence 初值为 1，0 保留为无效值。push 成功后将 type、按 FIFO 成功接受顺序递增且不回绕的 uint64 sequence、payload 字节副本存入尾槽；队列拥有其内部副本，调用方仍保留源缓冲区所有权。满队列、payload 超限或资源/序号耗尽均不覆盖旧条目、不部分写入、不消耗 sequence。sequence 达到最大值后可接受该最大值事件一次，随后该队列停止接受新事件并返回 `EXHAUSTED`。当 pop 返回 `EMPTY` 时，若输出参数非空则将 view 清零、required size 置 0；调用方的 payload buffer 不写入。无效参数则按明确错误结果返回且不访问无效地址。

pop 在空队列返回 `EMPTY`，view 清零、required size 设 0 且不改变队列。若 payload buffer 不足，返回 `TOO_SMALL`，填充队首的 type/sequence/payload_size 和 required size，但不复制、不移除事件；容量充足才完整复制并移除队首。close 仅在空队列成功；非空返回 `BUSY` 且不丢弃队列内容。单实例操作由调用方外部串行化；不是 SPSC/MPSC/MPMC 并发队列。

### 3.2 CORE-004 验收条件

1. 容量 Q：连续成功 Q 次，第 Q+1 次返回 FULL；前 Q 个事件的 type、sequence、payload 次序不变，队列不覆盖、不丢弃。
2. FIFO sequence 仅对成功 push 连续递增；满、payload 超限及非法输入不消耗 sequence。
3. payload 0/P/P+1、NULL/非零 size、固定容量边界、required size 输出及 too-small pop 保留队首事件均有断言。
4. 输入缓冲区在 push 后修改/释放不影响队列副本；pop 的输出完全匹配；pop 后槽位按实现清理约定复用。
5. empty pop 返回 EMPTY，view 清零且 required size 置 0；payload buffer 不写入。非空 close 返回 BUSY 且队列内容仍可 pop；空 close 恰好释放一次。
6. capacity × slot size 溢出、Core owner budget 超限、底层分配失败、deallocate size/alignment 配对均有注入测试；不发生 per-event 分配。sequence 首项为 1；测试注入 `UINT64_MAX` 时最大序号只出现一次，后续 push 返回 EXHAUSTED、不回绕。CORE-004 在同一 Core 同时创建队列与 CORE-002 池或已获准的 CORE-003 registry，验证共享 owner budget；该断言属于 CORE-004，不作为 CORE-003 的前置测试依赖。
7. 严格 C11、ASan/LeakSanitizer、UBSan 和现有 Core/C/C++ ABI 回归通过；这些组件测试不代表完整 M0/M1 验收。
8. Core 进入 destroy-eligible 的 `STOPPED` 状态后，若 Queue 仍有效则销毁 owner Core 返回 `BUSY` 且 queue/payload/budget 完整；停止生产并排空 queue 后关闭，owner 可销毁且预算恢复。另测 stop 后 owner 仍有效时 queue 可安全排空和 close；本批不得推断 Core stop 会自动丢弃或清空队列。

### 3.3 与后续 Runtime、Timer、Operation、Poll 的兼容边界

- 本队列只保证单队列内成功 push 的 FIFO 顺序和该队列自己的 sequence；sequence 不是跨队列、跨重建实例的全局顺序号。多队列合并顺序、Timer 同期限排序及 DES delta 规则仍由后续 Runtime/DES 契约决定。
- 队列是外部串行原语；后续 Timer/Poll 调用只能由单实例串行执行上下文操作它。真实 HAL 的异步回调不得直接改 Core 状态，须由后续 HAL/Runtime 入口按获批并发契约转入受控入口。
- 当前 `push` 不预留容量、不区分事件优先级，也不保证完成事件可入队。Operation 若要承诺 submit 已受理后最终可记录完成，必须在 submit 前保留完成记录/容量，或由另一获批的有界完成队列承担；普通事件占满此 FIFO 后再 push 完成事件不构成安全实现。该预留/专用队列不属于 CORE-004 首片，须在 CORE-006/Operation 契约中明确资源上限及回收条件。
- Timer cancel 只阻止尚未派发的事件；已入队/已派发事件的取消与 stale-target 拒绝由后续契约定义。实例域/slot/generation 可作为未来目标引用，但 Timer 不得持有裸业务对象地址跨生命周期；队列关闭要求先停止生产并完成所有权明确的 drain/cancel。
- 因此 CORE-004 可作为后续 Poll/DES 的有界存储基础，但不能单独满足 Timer 调度、Operation 完成责任、优先级、完成容量预留或异步并发语义。

## 4. 直接依赖与正式任务关系

|候选任务|直接依赖（保持 YAML DAG）|CORE-002 实际提供的依赖面|尚未包含|
|---|---|---|---|
|CORE-003|CORE-002 + GATE-M0|owner-aware `uim_pool_open/take/release/close`、每实例汇总预算、C11 对齐/失败处理基础；CORE-002 已在 main `835d89e52097f89652c1e0182c53e277a49f33a4` 合并并有该 Head 的 CI/本地测试证据|Runtime poll、DES、异步 operation、Timer、网络身份/密码认证|
|CORE-004|CORE-002 + GATE-M0|owner-aware `uim_pool_open/take/release/close`、同一 Core 聚合 budget 和有界分配基础；CORE-002 已在 main `835d89e52097f89652c1e0182c53e277a49f33a4` 合并并有该 Head 的 CI/本地测试证据|CORE-003 handle 字段、事件路由、Runtime/Poll/DES、并发生产者、HAL/Provider integration|

不得删除正式 DAG 的 GATE-M0 边，不将 `CREATED` 或 `BLOCKED_PENDING_DEFINITION` 改为 `READY`。若维护者希望在完整 M0 前采用既有阶段本地 L-B 例外，批准文字须明确该例外只授权所列 branch/path/test，不代表正式 Gate 通过；未明确则等待正式前置条件。

## 5. 精确的候选产品写入范围

**CORE-003 单独批次建议五个路径：**

- `core/runtime/handle_internal.h`
- `core/runtime/handle.c`
- `core/CMakeLists.txt`
- `tests/core/test_handle.c`
- `tests/core/CMakeLists.txt`

**CORE-004 单独批次建议五个路径：**

- `core/runtime/event_queue_internal.h`
- `core/runtime/event_queue.c`
- `core/CMakeLists.txt`
- `tests/core/test_event_queue.c`
- `tests/core/CMakeLists.txt`

两批不包含 `include/uim/core.h`、`device.c`/`device_internal.h`、Public ABI、M0 门禁、正式 REQ/TC/YAML、Runtime/Poll/DES/Host/HAL/Provider 代码。两批共享 CMake 清单，因此建议先完成 CORE-003 PR，再以其实际 main 合并 SHA 为 CORE-004 基线；这是避免构建清单冲突的交付顺序，不改变任务 DAG。

若实现前的独立详细设计发现必须修改清单外的产品文件，应先暂停该修改，只提交新增路径及必要性供维护者另行批准；不能用 `core/runtime/**` 通配符替代以上精确路径。

## 6. 合并、验收及未决项

每个产品批次须在精确 PR Head 上通过 Debug strict、Core CTest、ASan/LeakSanitizer、UBSan、C/C++ ABI 和所有受影响既有回归；测试空收集必须失败。独立 Reviewer 检查 ownership、budget、generation/sequence 溢出和拒绝路径。普通 CI/评审问题按有效 M1 授权自主修复；不得合并失败或仍排队的 CI。任何单批 PR 都不生成正式 ACCEPTED，不降低完整 M0/M1、L-C 或分支保护要求。

集中批准建议覆盖：

1. CORE-003 的私有 handle 结构、实例域分配、generation 不回绕/槽位退休、跨 registry/陈旧拒绝和 close-BUSY 语义。
2. CORE-004 的私有 FIFO、固定容量及 payload 参数、复制所有权、满/空/缓冲不足语义、sequence 不回绕和外部串行边界。
3. 两组各自的五路径写集及本节验收闭包；每组是独立 L-B 批次，完成一组不自动授权另一组。
4. 明确当前批准只允许候选评审；产品实现仍需维护者针对 CORE-003 和 CORE-004 的独立实施批准，或在一条回复中逐组批准两个明确 L-B 范围。既有 L-A 执行方式、有效期、预算与撤销规则不重新申请或重算。

推荐方案理由：把 stale-reference 安全和队列容量/顺序先做成可独立测试的私有原语，避免提早进入异步 DES/HAL、线程并发、真实设备或公共 ABI。风险是它们尚未连接到 Runtime，组件测试仅证明原语；后续 CORE-006 集成仍需独立契约、任务范围和系统验收。
