# SIM-001..004 / HAL-001..002 最小可运行闭环候选契约

状态：**设计候选，未批准产品实施**。此文件不改变正式 REQ/TC、任务 DAG、GATE-M0、M0/M1 验收或任何授权。基线：UIM main `e3d52086ddc855a40df4bd908732025e282736bc`。

## 0. 权威依据与共同边界

- 用户已确认方向：`PRODUCT_VISION.md` D3/D5 要求仿真优先、C11 Device Core、C++17 Simulator 与统一 HAL 方向；未确认具体接口、时间排序或量化验收。
- 正式任务定义：`engineering/tasks/M1/UIM-ENG-SIM-001.yaml` 至 `SIM-004.yaml`、`HAL-001.yaml`、`HAL-002.yaml`。SIM-001/002 的 `requirement_refs`/`test_refs` 为空；SIM-003/004、HAL-001/002 映射的是 candidate REQ/TC，source traceability 标为 UNVERIFIED / PROPOSED_NOT_RUN。六项均 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`，且均直接依赖 GATE-M0。
- 代码事实：Core 是 C11 静态库，现有公开 ABI 只有同步生命周期；CORE-003/004/005/006 是私有原语。CORE-007 候选只含私有 poll helper，不提供公开 Core poll、Core-owned manager assembly、Host 或 HAL seam。`simulator/kernel/`、`platforms/simulation/`、`tests/simulator/`、`tests/platforms/` 当前均未实现。
- 设计资料：`PRODUCT_VISION.md`、`PRODUCT_SCOPE.md`、`PRODUCT_CAPABILITIES.md`、`PRODUCT_ROADMAP.md`、`engineering/knowledge/DOMAIN_MODEL.md` 与 recovered architecture/specification drafts 仅提供方向或候选上下文；`engineering/source_manifest.yaml` 中原始规范未达到已批准冻结状态。

本组建议按 SIM-001 → SIM-002 → SIM-003 → SIM-004 与 HAL-001/HAL-002 汇合，分六个独立 PR。这个实施顺序仅为候选排程，不新增正式依赖边。SIM-001/002 都只依赖 GATE-M0；SIM-003 依赖 SIM-001/002；SIM-004 依赖 SIM-003；HAL-001/002 各依赖 CORE-007、SIM-004、GATE-M0。CORE-007 的私有候选若最终获批和交付，仍不能自动解决 Core 与外部 Host 的接口集成问题。

**任务写权差异：**SIM YAML 当前仅允许 `simulator/kernel/**`，HAL YAML 当前仅允许 `platforms/simulation/**`。各候选新增的 `tests/simulator/**`、`tests/platforms/**` 与根 `CMakeLists.txt` 不在 formal `allowed_write_paths` 内；即使本候选获批，局部实施授权仍须显式包含这些精确路径。候选路径列表不能当成当前 formal/MAEF 写权限。

### 本轮收敛的仿真时间与事件顺序候选决策

以下是本候选拟提交维护者批准的具体语义，仍不是正式冻结规范：

1. 一次 Simulator run 绑定唯一 VirtualClock/epoch；仿真时间是 `[0, UINT64_MAX]` 纳秒。VirtualClock 本身只做 absolute `advance_to(target)`，不计算加法；产生相对 deadline 的调用者必须用 checked-add，溢出显式失败且不排事件、不改旧事件。SIM-002/003 是同一 Scheduler/Clock 绑定域：接口传入标量 ns，不承诺运行时识别调用者从另一个 epoch 复制来的裸整数，因此“不可混用”是 caller 前置条件，不是跨 epoch token 检测。后续跨层 ABI 若要运行时拒绝异域值，必须传入带 domain/epoch 身份的类型并另行批准。仿真值在单次运行域内精确，`uncertainty_ns=0` 仅表示虚拟时间模型，不代表现实物理时钟精度。
2. Scheduler 的全序候选为 `(time_ns, delta_cycle, priority, scheduler_sequence)` 升序；同 timestamp、同 delta、同 priority 内严格按 scheduler_sequence FIFO。priority 数值越小越先执行。每个 scheduler_sequence 单调唯一，不回绕；耗尽后拒绝新增/重排而不改旧事件。该候选借鉴 `include/uim/candidate.h` 的事件键字段，但不把该 candidate header 升格为公共 ABI。
3. 每个 Scheduler 记录当前 timestamp 是否已处理过事件及 `last_processed_delta`。初始时刻尚无已处理 delta，外部 schedule/reschedule 到 `now` 分配 delta 0；正在处理 callback 时，schedule/reschedule 到当前 timestamp 分配 `current_delta+1`；callback 外的 idle 调用若该时刻已处理过事件，分配 `last_processed_delta+1`。目标时间大于 now 的 schedule/reschedule 初始 delta 为 0。delta 溢出显式失败，旧 heap key/token 不变；成功 reschedule 取新的 scheduler_sequence，但 token 身份保持有效。这样新因果事件不会越过当前 delta 尚未执行的事件，同一 delta/priority 内 FIFO。候选 priority 数值越小越早，仍须维护者确认。
4. Scheduler/Dispatcher 拒绝 `deadline < current_time`，不插入事件、不改输出。VirtualClock 的推进仅由 DES Loop 独占；DES `run_until(end < now)` 返回 `CLOCK_REGRESSION` 且无状态变化。防御性检测到 `heap.peek.time < now` 时，DES 返回 `STALE_EVENT`，不回退时间、不 pop、不消费该事件，保留给 caller 取消/诊断。

### Host-facing 接口契约 OPEN

现有 Core 没有公开 Poll API 或 manager composition/lifecycle API。CORE-007 的 `uim_core_poll_step` 仍是私有符号，依赖内部 Timer、Operation、Handle Registry、Event Queue 对象。维护者已选择“稳定、最小的公共 C ABI”作为长期 Host/Core 边界；不采用 Simulator 长期依赖 Core 私有头文件的架构。

具体 API、时间域、生命周期、资源/失败语义及精确 Core 实施路径仍是未批准候选，单列于 `CORE-HOST-FACING-ABI-CANDIDATE.md`。该候选不改变 CORE-007 私有契约，也不授予 ABI 或产品实现权限。HAL-002 在该候选契约获批并完成独立 Core ABI 实现、实际集成条件明确前继续 BLOCKED；不通过链接技巧、测试替身或把 ABI 实现塞进 HAL-002 文件范围来规避。

## 1. SIM-001 Virtual Clock

**产品目标/来源：**提供 Simulator 内可重复、可注入、单调递增的整数纳秒时间源，为后续 deadline 与 Core Poll 提供同一仿真时间域。来源为 D3/D5、任务 `SIM-001` 及 `SIM-004` 对 `SIM-001` 的正式依赖；没有已批准的跨重启时间语义或时钟 ABI。

**候选接口与行为：**私有 C++17 `uim::sim::VirtualClock`；构造时给定初始 `uint64_t now_ns`，只读 `now_ns()`；`advance_to(target_ns)` 仅由 `DesLoop` 通过受控私有/friend seam 调用，只允许 `target_ns >= now_ns`，回退返回 `ClockRegression` 且不改状态；同值推进合法；无墙钟读取、sleep、后台线程或自动增长。拷贝/移动语义需禁止别名破坏单调状态，建议不可拷贝、不可移动并由唯一 Scheduler/Host 所有。

**精确候选写集：**

- `simulator/kernel/virtual_clock.hpp`
- `simulator/kernel/virtual_clock.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_virtual_clock.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**公开 Core/HAL ABI、真实时钟/休眠、Scheduler/Heap、Core 内部文件、正式任务/REQ/TC/DAG、全局随机源或无关实验模块。

**资源/生命周期：**固定对象、无动态分配；时间为 `uint64_t` 纳秒；只由外部串行调用，不声称线程安全。

**可执行验收：**初值、单调推进、同值、回退保持原值、0 和 `UINT64_MAX` 边界；strict C++17 warnings-as-errors；Debug 与必要 sanitizer；测试确认无真实时间依赖、无动态 tick loop；目标 CTest 仅本 Task 测试。

**影响/依赖/风险：**不影响 C ABI；SIM-002/003/004 和 HAL-001/002 的候选依赖。时钟域单位由 CORE-005 的 ns 参数支持，但时钟 epoch/重启比较仍 OPEN；只承诺单次模拟会话内单调，不推导持久 epoch。

## 2. SIM-002 Indexed Event Heap

**产品目标/来源：**为有限容量的仿真事件提供可预测排序和按句柄取消，供 SIM-003 调度；来源为正式任务 `SIM-002`、D5 方向与 `SIM-003` 依赖。没有独立 REQ/TC 映射。

**候选接口与行为：**私有 C++17 `IndexedEventHeap(capacity)`；`schedule(order_key, event_key, out_token)`、`reschedule(token, new_order_key, new_event_key)`、`cancel(token)`、只读 `peek()`、`pop()`。`order_key` 为 `(time_ns, delta_cycle, priority, scheduler_sequence)`；Heap 仅按给定完整键排序，不自行生成 delta/sequence，也不读 Clock。reschedule 原位原子更新排序键与 event_key、保持 Scheduler token 有效；stale token 返回 InvalidHandle 且 heap/index/payload 不变。Scheduler 在调用前验证时间/序号，生成完整新键和 event_key；拒绝重排时旧 key/位置/event_key 完全不变。取消/弹出后 token 失效；generation 耗尽显式失败，不回绕。容量创建时固定，超容返回 Full。Heap 不调用 callback、不拥有 Core Event/Operation payload。event payload 为不可变 `uint64_t event_key`（由 Scheduler/Host 映射），避免隐藏动态分配和借用指针寿命。

**精确候选写集：**

- `simulator/kernel/indexed_event_heap.hpp`
- `simulator/kernel/indexed_event_heap.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_indexed_event_heap.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**不实现 Scheduler/DES 回调、Core Poll、全局顺序 oracle、随机生成、取消后的业务副作用或跨模块重构。

**资源/生命周期：**在构造时一次性分配恰好 `capacity` 个节点与索引数组（或同等可证明不增长的定长存储）；仅调用 `vector::reserve` 而允许容器后续增长不满足本约束。每个 token/payload 固定宽度；操作最坏 `O(log capacity)`、peek `O(1)`；无增长式容器、无隐藏 payload 分配。容量/字节乘法溢出和分配失败在创建时失败。

**可执行验收：**0/1/N/N+1 容量、order_key 各字段升序、同 timestamp/delta/priority FIFO、原位 reschedule 上调/下调 heap index 并原子替换 event_key、stale token 重排失败时旧事件和 event_key 完全不变、已取消/旧 generation token 拒绝、generation 耗尽、重复取消、容量无增长；strict C++17、ASan/LSan、UBSan、确定性重复向量。scheduler_sequence 耗尽测试归 SIM-003。

**影响/依赖/风险：**不影响 C ABI；依赖 SIM-001 仅由 SIM-003 共同组合，SIM-002 本身不持有 Clock。多维顺序和 delta 因果闭包是重大候选语义，须获维护者批准且与恢复的原规范核对。若来源语义冲突，停止扩展 Scheduler 语义并先解决该决策。

## 3. SIM-003 Event Scheduler

**产品目标/来源：**组合 Virtual Clock 和 Indexed Event Heap，提供确定、有界的 schedule/cancel/peek/pop-due 机制；来源为任务 `SIM-003`、candidate `MVP-REQ-062/TC-CAND-062`（UNVERIFIED/NOT_RUN）、SIM-001/002 直接依赖。

**候选接口与行为：**`EventScheduler(clock, capacity)`；`schedule(time_ns, priority, event_key,out_token)`、`reschedule(token,time_ns,priority,event_key)`、`cancel(token)`、`next_deadline()`、`pop_next_due(out_event)`。Scheduler 不执行事件 handler；键按 `(time_ns,delta_cycle,priority,scheduler_sequence)` 升序。同 timestamp/delta/priority 由单调 sequence 保持 FIFO。Scheduler 维护当前 timestamp 的 `has_processed` 与 `last_processed_delta`：初始 `now` 尚未处理时外部 schedule 为 delta 0；callback 内向当前 timestamp schedule 为 `current_delta+1`；callback 外 idle 时若该 timestamp 已处理过事件，则为 `last_processed_delta+1`；未来 timestamp 首次排入为 delta 0。reschedule 使用相同 delta 分配规则，成功时取新 sequence、保留 token 身份；失败完全不改旧事件。SIM-002/003 共享一个 bound Clock，接口只接收裸 `uint64_t` ns，epoch 来源是 caller 前置条件而不做运行时检测。VirtualClock 只在 `[0,UINT64_MAX]` 纳秒域单调推进；该模块不做时间加法，deadline 偏移由调用者 checked-add。Scheduler 拒绝 `time_ns < now`；pop 仅在 `time_ns <= now` 时成功。sequence/delta 不回绕；耗尽时拒绝且不改变现有事件/token。

**精确候选写集：**

- `simulator/kernel/event_scheduler.hpp`
- `simulator/kernel/event_scheduler.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_event_scheduler.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**事件 callback 执行、世界模型/环境值、Core 私有对象操作、wall-clock 驱动、外部 HAL 调用、擅改 formal `REQ-062` 或 TC。

**资源/生命周期：**拥有 Heap、借用不可移动 Clock；Heap 固定容量。每次操作单一 heap op `O(log N)`；token 只在 scheduler 生命周期内有效；构造/析构顺序由 caller 保证。

**可执行验收：**初始 now 外部排入 delta 0；current delta callback 内排入下一 delta；idle 在已处理 now 增 delta；未来时刻 delta 0；重排到 current now 遵循相同 delta 规则且新 sequence 保 FIFO；delta/sequence 耗尽时旧事件/token 完全不变；priority 与 FIFO tie-break 重复运行一致；过去 deadline 拒绝且不变；stale heap key 防御检查且可 cancel 进行异常恢复；run_until 之外无法调用 Clock advance；多次 peek 无变更；heap full 稳定；跨 epoch 按 caller 前置条件约束、不声称运行时检测；strict C++17 和必要 sanitizer。

**影响/依赖/风险：**SIM-001+002；依赖 GATE-M0。私有 C++ API，不改产品 ABI。新 delta/priority/sequence 是候选语义，须维护者批准并核对恢复规范；不兼容时不得声称 REQ-062 已实现。

## 4. SIM-004 DES Loop

**产品目标/来源：**提供可显式推进的离散事件循环，在 deadline 顺序下推进 Virtual Clock 并分发事件，供后续仿真 Runtime Host 集成。来源为任务 `SIM-004`、candidate `MVP-REQ-061/TC-CAND-061`（UNVERIFIED/NOT_RUN）、SIM-003 直接依赖及 D3 仿真优先方向。

**候选接口与行为：**dispatcher 是 `DispatchStatus (*)(uint64_t event_key, void *context) noexcept`；`run_until(end_ns, max_events)` 返回 `{status, events_dispatched}`。每轮先 `peek next_deadline`；若无 deadline 或 deadline 大于 `end_ns`，推进 clock 到 `end_ns` 并返回；否则先检查剩余事件预算，再推进 clock 到该 deadline，调用 `pop_next_due` 取得事件，计数加一后同步调用 dispatcher。不得先弹出未来事件。dispatcher 不得阻塞、递归进入 DES loop 或抛异常；返回失败时事件已消费、计数包含此次调用、clock 保持在该事件 deadline，DES 返回失败而不自动重放。预算耗尽时返回 `BudgetExhausted`，clock 保持当前值、未弹出的事件保留；同一时间出现 N+1 事件时不静默丢弃。dispatcher 在处理期间新增当前 timestamp 的事件进入 `current_delta+1`；当前 delta 中尚未处理的事件先处理，新事件只与目标 delta 内事件按 priority/sequence 排序，由本次剩余预算决定是否继续处理。

**精确候选写集：**

- `simulator/kernel/des_loop.hpp`
- `simulator/kernel/des_loop.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_des_loop.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**宿主睡眠/真实时间、自动 Core poll、隐式无界 drain、Core 生命周期管理、随机源/场景系统/世界模型、变更正式排序语义。

**资源/生命周期：**每次运行上限 `max_events`，固定 Heap 容量；无任务创建/动态线程；借用 Scheduler/Clock/dispatcher 的生命周期须覆盖调用。

**可执行验收：**无事件、单事件、边界恰时、同刻 FIFO 与 delta 因果轮次、dispatcher 新增同刻事件进入下一 delta（当前 delta 未处理项先执行，新增项在目标 delta 内按 priority/FIFO）、预算 0/N/N+1、run_until 终点无事件时推进至 end、预算耗尽保留未弹事件、dispatcher 失败后事件已消费且 attempt 计数增加/clock 留在 deadline，再次 run 不重放、过去 deadline 拒绝、run_until(end<now) 不改 clock/heap、检测 stale heap time<now 时报告 StaleEvent 且不回退/pop/消费并可显式 cancel 后恢复、UINT64_MAX/sequence/delta 边界；strict C++17、Debug、ASan/LSan、UBSan。该任务只验 DES 机制，不声称 100-Core 场景完成.

**影响/依赖/风险：**SIM-003；候选 REQ-061/TC-CAND-061 尚未授权/可执行。callback 失败后不重放语义是重要候选决策，需评审批准；若维护者不接受，应在实施前修订契约。

## 5. HAL-001 Clock/Timer HAL（Simulation Adapter）

**产品目标/来源：**为仿真 Host 提供 Virtual Clock 的只读单调时间和有限的唤醒 deadline 接口，使 Host 可把 Core 下一 wake deadline 排入 SIM Scheduler；来源为正式 HAL-001 `MVP-REQ-064/TC-CAND-064`（来源 UNVERIFIED、测试 PROPOSED_NOT_RUN）、D5 与依赖 CORE-007/SIM-004。

**候选接口与行为：**仿真专用 C++ adapter `SimulationClockTimerHal`，借用 VirtualClock 与 EventScheduler；`now_ns()` 只读当前虚拟时间；`arm_wake(deadline_ns, owner_key, out_token)` 设置或更新 wake 并返回 HAL 的 `{slot_index,generation}` token；`disarm_wake(owner_key)` 幂等取消；DES 将 Scheduler 弹出的 event key 传给 `consume_wake_event(event_key)`，仅当 slot/generation 与当前 armed 记录匹配时清除该 wake 并返回 owner key。Event key 固定编码 32-bit slot index 与 32-bit generation；最大 Host 槽数受 `UINT32_MAX` 限制，generation 不回绕；slot disarm 后若复用给新 owner，generation 必须递增并保留该 slot 代次，不得重置，以阻止旧已派发 event_key 的 ABA 命中。

新 owner 的 arm 与已消费 wake 后同一 owner 的 re-arm 均先预留 `generation+1`，通过 Scheduler `schedule` 创建新 heap token/event key；只有 schedule 成功后才提交 slot owner、generation、scheduler token 和 armed 状态。当前仍 armed 的同一 owner 更新则用 Scheduler `reschedule` 原子替换排序键及 event key，成功后才提交 generation/token 输出。re-arm/update 的 past deadline、sequence/delta/generation exhaustion、full 等失败不更改 slot 内容或旧 heap 节点；新 owner schedule 失败不占 slot。`consume_wake_event` 成功后将 slot 置为 Idle 并清空已失效 Scheduler token，但保留 owner mapping 与 generation；随后该 owner 的下一次 arm 使用新的 `schedule` token，而不是对已弹出的 token 做 reschedule。

deadline 等于 now 时进入下一可运行 delta；deadline 早于 now 则拒绝且旧状态不变。若 Scheduler 返回 stale token，不能断言旧 heap 节点仍存在；HAL 保留 owner/token 诊断记录、标记 Faulted 并返回 Internal。该状态下旧事件不被声称保留；`disarm_wake` 清除本地 Faulted 记录后，Host 可显式重新 arm。已被 DES 弹出但尚未消费的旧 event key 若 generation 不匹配，返回 StaleEvent 且不能清除新 wake。它不访问真实 timer/peripheral、不休眠、不调用 Core Poll，不定义公开 C ABI。每 Host 最多一个 wake；owner key 在 adapter 生命周期内不复用。多个 Core deadline 分别排队，由 HAL-002 选择最早 deadline.

**精确候选写集：**

- `platforms/simulation/clock_timer_hal.hpp`
- `platforms/simulation/clock_timer_hal.cpp`
- `platforms/simulation/CMakeLists.txt`
- `tests/platforms/test_simulation_clock_timer_hal.cpp`
- `tests/platforms/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**修改 `include/uim/core.h`、真实平台 HAL、设备 Core 内部、通用 OS timer、sleep、外部 Runtime Host、Core manager ownership；不将模拟时钟称为真实时钟验证。

**资源/生命周期：**预先配置最大 Host 数且不超过 `UINT32_MAX`；每 Host 最多一个 wake slot，容量耗尽显式返回；slot 固定存储 owner key、scheduler token、HAL generation、状态；slot 复用必须递增 generation 且不回绕；持有 Scheduler/Clock 借用引用，Host 生命周期终止时 disarm；无动态扩容。

**可执行验收：**clock 值与 Scheduler 一致；owner key 唯一、多 Host 隔离；event key 的 slot/generation 编码无别名；新 owner 与已消费 owner re-arm 均用 Scheduler schedule，失败不占/不改 slot，成功才提交新 token/generation；armed owner 更新用原位 reschedule，成功无需额外容量且仅新 deadline 生效；past deadline、sequence/delta/generation exhaustion 或 full 时旧 heap node/event key/token/mapping 完全不变；stale Scheduler token 时进入 Faulted，保留诊断记录但不声称事件仍存在，disarm 后显式 re-arm 恢复；slot 复用 generation 不重置；重复 disarm 安全；wake 弹出后仅匹配 generation 可清除记录，旧 generation consume 不影响新 wake，重复/过期 consume 拒绝；同 timestamp 多 Core wake 独立保留且只消费一次；无 wall clock；strict C++17 与 sanitizer.

**影响/依赖/风险：**SIM-004/CORE-007。当前 CORE-007 只定义 private next-wake result，不定义 HAL 的注册/更新调用；如何从 Host 收集每个 Core 的 deadline 仍依赖 HAL-002 接口 seam 决策。HAL-001 单独不构成 Core Timer 驱动或正式 HAL ABI。

## 6. HAL-002 Runtime Host

**产品目标/来源：**仿真侧以统一所有权管理 Core 实例的创建、同步启动/停止、Poll 调度、事件分发和安全销毁，并由 DES 虚拟时间驱动；来源为正式 HAL-002 `MVP-REQ-065/066` 与 candidate `TC-CAND-065/066`（来源 UNVERIFIED/NOT_RUN）、D3/D5、依赖 CORE-007/SIM-004。目标是最小单机仿真 harness，不宣称生产 Host 或 100 实例验收。

**候选接口与行为：**`SimulationRuntimeHost` 通过已批准的 `include/uim/core_runtime.h` 公共 C ABI 使用 Core，借用 `DesLoop` 与 `SimulationClockTimerHal`；`add_instance(config)` 创建 Core 并事务式打开 manager assembly；`start/quiesce/stop` 调用 ABI 生命周期；`run_until(time,budget)` 推进每个 ready instance 的有界 Poll，并把同 domain/epoch 的 next-wake 纳入 DES；Event 通过显式 pop，Operation completion 通过 peek/consume，由 Host 复制用户数据但不取得 Core manager 所有权。每实例串行调用；停止先 quiesce、取消 timers、保留并排空已生成 Event/Completion，再 stop/close/destroy。失败保留对象供恢复，不静默丢弃或伪报取消。跨 Core 未定义全序。

**精确候选写集：**

- `platforms/simulation/runtime_host.hpp`
- `platforms/simulation/runtime_host.cpp`
- `platforms/simulation/CMakeLists.txt`
- `tests/platforms/test_simulation_runtime_host.cpp`
- `tests/platforms/CMakeLists.txt`
- 根 `CMakeLists.txt`

如经评审证实该集成必须修改 Core/public ABI 或 CORE-007 列外路径，应停止 HAL-002 实施，另行提交接口决策和授权；不得自行扩大写集。

**不允许：**在 HAL-002 PR 中改 `core/**` 或 `include/uim/**`、依赖 Core 私有头文件、改 Simulator 内核排序契约、增加真实异步 worker、硬件操作、网络/Provider/World、绕过 GATE-M0、修改正式 REQ/TC/DAG 或宣称正式验收。Core ABI 必须先由独立获批并合并的 Core 产品 PR 提供。

**资源/生命周期：**每实例固定配置 memory/manager/event/timer/operation 上限；超过实例数/预算明确失败。Borrow 与 owner 单实例隔离；异常/部分创建按逆序 rollback；关闭/停止不得遗失待处理 completion 或伪报取消成功。Host 不复制 Core-owned payload/result。

**可执行验收：**0/1/多个实例隔离；生命周期正常/部分创建失败/停止后销毁；确定虚拟时钟推进、Timer deadline 驱动 poll；Event/Operation completion 不丢不重复且由显式消费释放；队列满/backpressure；预算耗尽与 next wake；一个实例失败不污染其他；重复相同输入结果一致；无 wall clock/sleep；strict C11 Core + strict C++17 host 集成、Debug Core CTest、ASan/LSan、UBSan、必要 ABI probes、CI 与独立评审。

**依赖/风险：**正式依赖 CORE-007、SIM-004、GATE-M0 保留，不增加 DAG 边。现有 Core 无公开运行/Poll/manager assembly API，CORE-007 保持 private；因此 HAL-002 为 **BLOCKED**，直至 Host-facing Core ABI 候选获批准并在独立 Core PR 中实施合并，且本 HAL slice 获精确路径授权。ABI 所需 `include/uim/**` 与 `core/**` 变更不得混入 HAL-002 的 `platforms/simulation/**` 实施。

## 7. 独立评审与候选验收边界

每个任务需分别由未编写该契约的评审者检查来源与权限边界、真实依赖、路径完整/最小、时间确定性、固定资源、生命周期、失败/溢出、跨层所有权、测试可执行性及与正式 ABI/REQ/TC 的区分。评审通过只确认提案质量，不授予实现权限。

2026-12-13 两位独立评审者分别检查 SIM-001..003 与 SIM-004/HAL-001/HAL-002 及 M0 缺口分析；第一轮发现并推动修复 SIM-004 的未来 deadline 弹出顺序与 Heap 固定存储/未提供 reschedule 的表述，第二轮推动明确 dispatcher 错误计数、formal write path 差异、HAL-001 owner/token 与多 deadline 测试、HAL-002 条件阻塞以及 M0-A01/A03/A02/A04 的分类。依维护者新决策再复核后，SIM-001 保持单调时钟候选 PASS；第二位评审发现 SIM-002/003 还缺 epoch 可检测性边界、初始/idle/reentrant reschedule delta 分配及 advance 权限限制。候选现明确裸时间不做 epoch 运行时检测并限定 caller 前置条件、delta/sequence 分配规则及受控 Clock advance；独立复核确认 SIM-002/003 语义自洽，且 SIM-004 同刻 delta 顺序与 DES-only Clock 推进规则一致。以下均为候选设计质量结论，不构成实施授权或正式验收：

| 任务 | 独立候选设计评审 | 尚需维护者决策/边界 |
|---|---|---|
| SIM-001 | PASS | 会话内单调时间，不承诺跨重启 epoch |
| SIM-002 | PASS（候选语义） | 同一 bound Scheduler/Clock 的 epoch caller 前置条件，无运行时检测；delta/sequence 由 Scheduler 定义；正式 write path 不含 tests/root CMake |
| SIM-003 | PASS（候选语义） | 同刻 delta/FIFO/reschedule 与裸时间 epoch caller 前置条件；仍需维护者批准候选语义；正式 write path 不含 tests/root CMake |
| SIM-004 | PASS（候选语义） | callback 失败不重放、stale-event 保留供显式取消/诊断、仅 DES Loop 推进时钟；同刻新增事件进入下一 delta，仍须维护者批准候选排序语义；正式 write path 不含 tests/root CMake |
| HAL-001 | PASS（候选仿真 adapter） | slot复用 generation 不重置；consume 后 re-arm 新建 Scheduler token；不构成 Core Timer 驱动且依赖 HAL-002 seam；正式 write path 不含 tests/root CMake |
| HAL-002 | BLOCKED | 等待 Host-facing ABI 候选、实现与 producer 行为具备条件；不依赖 Core 私有头文件 |
| Core Host ABI | BLOCKED_ON_API_COMPLETENESS | 具体 ABI 未批准且缺少 public Timer/Operation producer API，端到端 Host 测试目前不能仅用公共 ABI 生成工作 |

两位评审均未建议修改正式任务依赖、DAG、GATE-M0 或产品 ABI；上述 PASS 不是授权/验收结果。

共同候选验收要求：PR 与任务一一对应；精确 Head 的实际测试记录/原始日志、strict C11/C++17、适用的 Debug/ASan/LSan/UBSan、Core 既有回归、独立评审及普通受保护分支集成。结果不得回写为正式 TC PASS/REQ ACCEPTED；未获批准的接口问题标 BLOCKED，不用 stub 或模拟 Core 替代集成证据。

## 8. 阶段授权方案（提案，不是授权）

建议待 CORE-007 产品交付或现行授权截止后，先进行 M1 阶段复评；若维护者届时批准下一阶段，可对明确的最多六个独立 PR **集中批次授权**，期限为授权消息生效起 14 天或六个独立产品 PR 交付孰先，且无自动续期。HAL-002 需先解除本文件列出的条件阻塞；若未解除，授权集合应只覆盖前五项，或另经维护者批准一个有明确需求价值/依赖的替代切片，不能为凑满六项而提前授权。每个 PR 仍绑定本文件的单项契约和精确路径；共享 CMake 文件只按顺序变更，不并行冲突。每次 Head 必须通过其任务测试、必要 sanitizers、独立评审和实际分支保护；不合并有未解决设计决策的任务。此提案不得覆盖当前 5/6 M1 授权的 2026-12-16T16:00:00Z 截止时间，也不构成预先续期。

**建议次序：**SIM-001 → SIM-002 → SIM-003 → SIM-004 → HAL-001 → HAL-002。HAL-001 与 HAL-002 在任务 DAG 中都依赖 CORE-007+SIM-004，HAL-001 先做仅减少集成风险，不是新增正式依赖。HAL-002 在 Core Host seam 的公共 ABI/private bridge 选择及单独的精确契约批准之前为 **BLOCKED，不属于本次六项可立即开工授权**；如授权批次开始时仍未解锁，本批最多包含前五项或需维护者批准替代切片。

## 9. M0 最小缺口消减建议（仅分析）

依据现有 `engineering/reports/M0_AUDIT_REPORT.md` 与 source manifest，M0 风险分为产品正确性/可验收性缺口和工程流程验证缺口；本建议不修改 gate/task/DAG/REQ/TC/验收状态。

### 影响产品正确性或证明产品正确性的缺口

- **M0-A01：**15/15 来源文档尚未达到完整原文且批准状态。此为需求定义/产品正确性的直接阻塞。最小做法是先恢复/核验用户原文，或按 D9 对关键目标形成并批准少量替代规范，不批量生成规范。
- **M0-A03：**80 条需求原文状态为 UNVERIFIED；80 个 candidate TC 均 NOT_RUN、`executable=false`、`expected=null`。这是可验收性缺口，不能据此宣布产品行为正确。最小做法是在批准需求/接口后，为实际纵向切片先建立可运行输入、正反例与独立断言，不批量“补绿”候选测试。
- **M0-A04：**审计确认正式 `schemas/time.schema.json` 的 20 位数字模式接受超出 `uint64_t` 的十进制值；当前该正式 schema 仍保留此模式。主线另有候选 `engineering/candidates/time.uint64.schema.json` 与 `tests/m0/test_remediation.py`，其中写有边界修正/测试设计，但它们不是正式 schema/正式验收；本轮未运行这些测试。先由维护者批准边界契约，再验证候选覆盖 `UINT64_MAX` 与 `MAX+1` 并修复正式验证路径；本轮不改。
- **M0-A05：**正式时间 schema 与 C `uint64_t` 间的 clock domain/epoch/uncertainty 语义仍未批准。新 Core Host ABI 候选提出单 domain+epoch、uint64 纳秒绝对值及 `uncertainty_ns=0` 的逻辑时钟边界，但在候选获批/进入正式规范前仍不得作跨 epoch 比较或声明 A05 已关闭。
- **M0-A11：**Core/DES/HAL 产品运行时缺失，直接影响确认的“真实 C Core 在 C++ 仿真中运行”方向；已批准的 CORE/SIM/HAL slices 可逐步填充，但不能以本地测试替代 100 个实际 Core 实例方向或正式验收。
- **M0-A02：**任务细化不足首先是工程调度/授权流程缺口；由于具体产品任务缺可核实输入、输出、错误和可执行验收，也会使实现行为不可判定。逐项候选契约可改善所选切片，但不能代替正式任务定义批准或把其余任务批量设为 READY。

### 主要属于工程流程/证据链的缺口

- **M0-A06：**正式任务写集与实际工程资产路径不一致。通过小范围获批任务资产修订明确唯一 owner，不误称产品运行时缺陷。
- **M0-A07/A10：**MAEF 兼容能力与宿主 Runner 尚未充分验证。用真实受控环境做功能探针，记录未验证能力；不在 UIM 重复实现框架或伪造执行凭据。
- **M0-A08/A09：**当前 strict gate 固定阻塞，execution/acceptance 状态模型不完整。保持 fail-closed；先设计并评审真实判定输入与状态机，再由单独获批工程任务实现，不把固定 `exit 2` 改成放行。
- **M0-A10 的评审/runner 部分与 A08/A09：**属于可复现工作流和证据可信度，不是产品逻辑正确性的证明。

### 最小实施次序建议

1. 对 A01/A03 选一个清晰纵向能力切片，确认原文或通过 D9 批准替代规范，写出可运行输入、断言、负例和证据绑定规则。
2. 单独处理 A04/A05 的 uint64 与时间域决策；在决策前不增加跨层时间 ABI。
3. 以已批准的 Core→SIM→HAL 闭环任务补 A11，并逐条积累集成和回归证据。
4. 另开工程治理批次，依序验证 A06、A07/A10、A08/A09；门禁代码变更必须有自己的审批和验收，不与产品 PR 混成一项。
5. 只在上述输入证据到齐后运行官方 M0 判定；报告真实缺口和失败，不改变正式状态，除非权威验收过程明确更新。

此顺序是工作建议，不更改正式 Gate 的准入条件或决定权限。
