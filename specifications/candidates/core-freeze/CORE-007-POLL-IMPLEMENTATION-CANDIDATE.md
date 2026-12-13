# CORE-007 Poll 与唤醒期限：候选实施契约

状态：候选，未批准实施；本文不改变正式任务、REQ/TC、DAG、GATE-M0 或验收状态。基线：UIM main `e3d52086ddc855a40df4bd908732025e282736bc`。

## 1. 来源与边界

- 正式任务 `engineering/tasks/M1/UIM-ENG-CORE-007.yaml`：标题“Poll及唤醒期限”；依赖 CORE-005、CORE-006、GATE-M0；`requirement_refs` 与 `test_refs` 为空；状态仍为 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`。任务只有宽泛的 `core/runtime/**` 路径，不能充当本契约的具体授权。
- 已确认产品方向：`PRODUCT_VISION.md` D3/D5（先仿真、C11 Core/C++17 Simulator/统一 ABI 与 HAL）；`PRODUCT_SCOPE.md` 将需求细化及实现写集批准留给单独审查。该方向不批准特定 Poll API。
- 当前实现事实：Timer Manager 的 `uim_timer_collect_due` 接收调用者提供的单调纳秒时间和 `max_events`，把到期通知写入 CORE-004 FIFO，并报告部分成功、剩余到期工作和下一 deadline；Operation Manager 的 `uim_operation_next_completion` 非消费地窥视有界完成 FIFO，须显式 ack；Event Queue 当前没有非消费的空/非空查询。CORE-005 与 CORE-006 均为私有组件，未接入公开 Core 生命周期、HAL 或 Simulator。
- `M1-CONTRACT-GROUPS-CANDIDATE.md` 的 Poll 草案仅为设计上下文，不是批准的接口或验收条件。

## 2. 目标与候选接口

为同一 Core 实例提供一次有界、非阻塞的调度步：按传入 `now_ns` 收集至多 `max_timer_events` 个到期 Timer 事件；报告 Event Queue、Operation 完成通知或尚有到期 Timer 工作时是否应立即再次运行；返回 Timer Manager 提供的下一唤醒 deadline。Poll 不执行用户回调、不启动 worker、不等待未来时间，也不替消费者取走普通事件或确认 Operation 完成。

候选私有接口（命名仅供讨论，不加入 `include/uim/core.h`）：

```c
typedef struct uim_poll_result {
  size_t timers_enqueued;
  int immediate_work;
  int next_wake_valid;
  uint64_t next_wake_ns;
} uim_poll_result_t;

typedef enum uim_poll_status {
  UIM_POLL_OK,
  UIM_POLL_INVALID,
  UIM_POLL_OWNER_MISMATCH,
  UIM_POLL_CLOCK_REGRESSION,
  UIM_POLL_QUEUE_FULL,
  UIM_POLL_QUEUE_EXHAUSTED,
  UIM_POLL_CONFIG_MISMATCH,
  UIM_POLL_BUDGET_EXCEEDED,
  UIM_POLL_INTERNAL
} uim_poll_status_t;

uim_poll_status_t uim_core_poll_step(
    uim_core_t *owner, uim_timer_manager_t *timers,
    uim_operation_manager_t *operations,
    uint64_t now_ns, size_t max_timer_events,
    uim_poll_result_t *out_result);
```

`max_timer_events` 必须大于零。Timer 已持有其实际 Event Queue 与 Handle Registry；Poll 从 Timer 查询同一个 Event Queue 的 pending 状态，不接受另一个 queue 参数。`uim_pool_belongs_to(pool, owner)` 及各 manager/registry/queue 的私有只读 `*_belongs_to(..., owner)` predicate 沿现有对象引用检查 pool、registry 与 queue 的归属，拒绝被不同 Core 拼接的 manager。Event Queue readiness 由 `uim_timer_manager_has_pending_events` 转发到 Timer 实际绑定的队列。所有 manager 生命周期由已有所有者管理；Poll 无自己的分配、容量或关闭步骤。

建议私有辅助接口签名：

```c
int uim_pool_belongs_to(const uim_pool_t *, const uim_core_t *);
int uim_handle_registry_belongs_to(const uim_handle_registry_t *, const uim_core_t *);
int uim_event_queue_belongs_to(const uim_event_queue_t *, const uim_core_t *);
int uim_event_queue_has_items(const uim_event_queue_t *, int *out_has_items);
int uim_timer_manager_belongs_to(const uim_timer_manager_t *, const uim_core_t *);
int uim_timer_manager_has_pending_events(const uim_timer_manager_t *, int *out_pending);
int uim_operation_manager_belongs_to(const uim_operation_manager_t *, const uim_core_t *);
```

Timer predicate 校验其自身 pool、Handle Registry 与绑定 Event Queue；Operation predicate 校验自身 pool 与 Handle Registry；Handle Registry/Event Queue predicate 沿自身 pool 校验。Timer pending predicate 只查询它绑定的 queue。

## 3. 行为语义

1. 先验证非空指针、同实例归属及非零预算；无效输入不修改输出、不推进任何组件状态。结果只有一个结构体输出，无可重叠的独立输出缓冲区。验证通过后在局部变量初始化所有结果，再调用 Timer。
2. `uim_timer_collect_due` 的有效 manager/参数路径必须总是写出精确已入队数；包括 queue full、sequence exhaustion、config poison、clock regression 和内部错误。成功入队事件数计入 `timers_enqueued`；queue full/sequence exhaustion/config mismatch 时保留已入队前缀，返回映射后的 Poll 错误并报告部分计数。不得丢弃或覆盖事件，也不得把部分成功伪报成全成功。
3. Timer 调用后非消费地查询它所绑定 Event Queue 的非空状态，并用 `uim_operation_next_completion` 检查是否有待确认完成通知。Poll 不 pop Event、不 ack Operation；次序和所有权继续由各自原语维护。
4. `immediate_work` 在 Event Queue 非空、存在待确认 Operation 完成通知、或 Timer Manager 尚有已到期事件未收集时为真；否则为假。普通事件与 Operation 的先后关系未定义为跨队列全序，Poll 不合并或重排它们。
5. 若 Timer Manager 报告下一个 deadline，则置 `next_wake_valid=1` 并原样返回该值；否则 `next_wake_valid=0, next_wake_ns=0`。到期积压时允许 deadline `<= now_ns`，同时必须报告 `immediate_work=1`。该字段仅代表 Timer 唤醒，不代表平台睡眠/时钟设置。
6. `UIM_TIMER_OK`/`QUEUE_FULL` 保留 Timer 的部分计数、due/immediate 标志和 deadline；Event Queue 非空及 Operation completion 状态仍参与 `immediate_work`。其余 Timer 错误保留精确已入队计数、将 wake 置为 invalid（0/false），`immediate_work` 仅反映仍可消费的 Event Queue 项与 Operation completion；Timer poison 后无法再推进的 timer 不算立即可执行工作。CLOCK_REGRESSION 不推进 Timer，但 Poll 仍检查已有 queue/completion pending。Timer 错误优先于后续 Operation readiness 错误；若 Timer 成功但 Operation readiness 查询失败，则返回 `UIM_POLL_INTERNAL`，保留已知 Timer/queue 结果。
7. 无效参数、零预算、owner mismatch 等 Poll 预检错误在调用 Timer 前返回，`out_result` 原样不动。Timer 返回 CLOCK_REGRESSION 时 Timer 状态不变；Poll 仍检查已排队事件与 Operation completion，发布零入队数、无 wake，`immediate_work` 仅反映这些实际 pending 状态。其它 Timer 错误也保留精确已入队计数；验证通过后所有返回路径均一次写入局部构造的结果结构，包括 runtime error 路径。Poll 将 Timer 错误码映射为本私有头文件中的 Poll 错误枚举；未知内部状态映射为 `UIM_POLL_INTERNAL`。接口不读取宿主时钟，不阻塞，不做实际 sleep。

## 4. 精确候选写集

允许修改路径：

- `core/runtime/poll_internal.h`
- `core/runtime/poll.c`
- `core/runtime/memory_internal.h`
- `core/runtime/memory.c`
- `core/runtime/handle_internal.h`
- `core/runtime/handle.c`
- `core/runtime/event_queue_internal.h`
- `core/runtime/event_queue.c`
- `core/runtime/timer_internal.h`
- `core/runtime/timer.c`
- `core/runtime/operation_internal.h`
- `core/runtime/operation.c`
- `core/CMakeLists.txt`
- `tests/core/test_poll.c`
- `tests/core/CMakeLists.txt`

修改既有 memory/handle/queue/timer/operation 路径仅限增加上述明确签名的只读 predicate、Event Queue pending 查询，以及保证 `uim_timer_collect_due` 在所有有效 manager/参数返回路径（包括内部错误和已发生部分 enqueue 时）都写出精确 `out_count`；owner 查询沿现有 pool/registry/queue 指针检查，不得声称不存在的 owner 字段。不得扩大为重构、改变既有状态机/资源预算/序列格式或替代已合并原语。禁止修改 `include/uim/core.h`、Device 生命周期/ABI、Simulator、HAL、正式任务/DAG/REQ/TC、MAEF 文件或其他产品功能。

## 5. 资源、生命周期与兼容性

- 单次工作上界为 `O(max_timer_events × configured_timer_capacity)`（现有 Timer 对每个到期事件扫描其固定容量）加常数次 readiness/owner 检查；使用既有固定容量/owner 预算，不新增动态分配、线程、锁、回调或宿主资源。
- 所有指针须在调用期间存活且管理器属于同一 `uim_core_t`；Core API 按当前同实例外部串行约定调用，不宣称线程安全或可重入。
- Poll 不取得 Event payload 或 Operation result 所有权；消费者仍通过现有接口读取/ack/release。队列满时 Timer 保留未派发记录供后续 Poll 重试。
- 无公共符号、结构或布局变化；既有 C ABI 保持不变。此私有 Poll 不等价于 HAL Runtime Host，也不执行 Async Operation；未来 Host/C API 的集成需独立任务定义与授权。

## 6. 可执行测试与候选验收

新增 `test_poll`，在独立构建中覆盖：

- 同实例组合正常运行；Timer、其 registry/queue 或 Operation/registry 任一属于另一 Core 时返回 OWNER_MISMATCH，输出和各队列内容不变。
- `max_timer_events=0`、空指针/无效输出按定义拒绝且不修改状态。
- 无 Timer、未来 deadline、精确到期、过期积压与同刻多个 Timer；验证有限计数、下一 deadline、立即再调度以及重复 Poll 后 FIFO 顺序/内容。
- 普通 Event Queue 待处理与 Operation completion 待处理分别使 `immediate_work` 为真；Poll 后事件仍在队列、完成仍待 ack；显式消费/ack 后才不再报告相应待处理项。
- Event Queue 满：保留已入队前缀和原始顺序，准确报告部分入队数/立即工作/期限；消费者腾出容量后使用同一 manager 再 Poll，确认剩余 Timer 事件恰好一次入队。
- Timer/Queue sequence exhaustion 或 Timer 配置 poison：验证准确错误、此前已入队事件保留、无重复或破坏；这些错误会 poison Timer（Queue sequence exhaustion 也不会因 pop 清除），不得宣称同一 manager 可恢复。按既有生命周期取消未完成 Timer、排空/关闭并重新创建受影响 manager/queue 后，才允许从干净实例继续。
- Clock regression：该次 Poll 不推进 Timer 时钟；随后以不小于既有最后时间的 now 重试，验证无回绕并按正常 deadline 恢复。
- 无 Timer deadline 时有效位及零值输出；`UINT64_MAX` 附近的到期与溢出行为不回绕。
- 生产库不含测试注入符号；公共 C/C++ ABI 探针不变。

候选验收：严格 C11 `-Wall -Wextra -Wpedantic -Werror`、Core CTest 全套、ASan+LeakSanitizer、UBSan 均通过；全仓既有测试回归通过；独立技术评审无未解决阻断；精确 Head 的必需 GitHub CI 通过。测试结果只证明对应实现，不构成正式 M1/GATE-M0 验收。

## 7. 依赖、局部例外与风险

正式 DAG 保留 CORE-005、CORE-006、GATE-M0 三条直接依赖，M1 GATE 仍依赖 CORE-007；不新增或删除依赖边。本候选假定 CORE-005/006 已合并，主线事实分别为 PR #37 / merge `b0408a6e473e049793d73de50c4ba06949e2006f`、PR #38 / merge `e3d52086ddc855a40df4bd908732025e282736bc`。

本地 M1 例外方案若获维护者批准，仅可按现行 L-B 单批方式覆盖本文件的 15 条精确产品代码/测试路径；本文件不是实施授权。当前阶段计数 5/6，最迟期限 `2026-12-16T16:00:00Z`，不得由本候选延期或重置。GATE-M0 未通过，任何局部实施例外都不移除正式依赖，也不改变 M0/M1 正式验收。

主要风险：Owner 查询需穿过现有 pool/registry/manager 关联，所有失败路径必须在推进组件前拒绝错误组合；Operation 与 Event Queue 是两个独立 FIFO，不能声称统一全序；Timer 到期事件不证明底层异步操作已取消或静默；当前私有 Poll 不直接被外部 HAL 使用。若维护者期待 public `uim_core_poll`、Operation 自动超时/取消、事件分发回调、跨队列全序或低功耗 Host sleep API，应先单独确定这些产品/ABI 决策，不能在本切片暗中加入。
