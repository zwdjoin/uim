# SIM-001..004 / HAL-001..002 最小可运行闭环候选契约

状态：**设计候选，未批准产品实施**。此文件不改变正式 REQ/TC、任务 DAG、GATE-M0、M0/M1 验收或任何授权。基线：UIM main `e3d52086ddc855a40df4bd908732025e282736bc`。

## 0. 权威依据与共同边界

- 用户已确认方向：`PRODUCT_VISION.md` D3/D5 要求仿真优先、C11 Device Core、C++17 Simulator 与统一 HAL 方向；未确认具体接口、时间排序或量化验收。
- 正式任务定义：`engineering/tasks/M1/UIM-ENG-SIM-001.yaml` 至 `SIM-004.yaml`、`HAL-001.yaml`、`HAL-002.yaml`。SIM-001/002 的 `requirement_refs`/`test_refs` 为空；SIM-003/004、HAL-001/002 映射的是 candidate REQ/TC，source traceability 标为 UNVERIFIED / PROPOSED_NOT_RUN。六项均 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`，且均直接依赖 GATE-M0。
- 代码事实：Core 是 C11 静态库，现有公开 ABI 只有同步生命周期；CORE-003/004/005/006 是私有原语。CORE-007 候选只含私有 poll helper，不提供公开 Core poll、Core-owned manager assembly、Host 或 HAL seam。`simulator/kernel/`、`platforms/simulation/`、`tests/simulator/`、`tests/platforms/` 当前均未实现。
- 设计资料：`PRODUCT_VISION.md`、`PRODUCT_SCOPE.md`、`PRODUCT_CAPABILITIES.md`、`PRODUCT_ROADMAP.md`、`engineering/knowledge/DOMAIN_MODEL.md` 与 recovered architecture/specification drafts 仅提供方向或候选上下文；`engineering/source_manifest.yaml` 中原始规范未达到已批准冻结状态。

本组建议按 SIM-001 → SIM-002 → SIM-003 → SIM-004 与 HAL-001/HAL-002 汇合，分六个独立 PR。这个实施顺序仅为候选排程，不新增正式依赖边。SIM-001/002 都只依赖 GATE-M0；SIM-003 依赖 SIM-001/002；SIM-004 依赖 SIM-003；HAL-001/002 各依赖 CORE-007、SIM-004、GATE-M0。CORE-007 的私有候选若最终获批和交付，仍不能自动解决 Core 与外部 Host 的接口集成问题。

**任务写权差异：**SIM YAML 当前仅允许 `simulator/kernel/**`，HAL YAML 当前仅允许 `platforms/simulation/**`。各候选新增的 `tests/simulator/**`、`tests/platforms/**` 与根 `CMakeLists.txt` 不在 formal `allowed_write_paths` 内；即使本候选获批，局部实施授权仍须显式包含这些精确路径。候选路径列表不能当成当前 formal/MAEF 写权限。

### 重要接口决策 OPEN

现有 Core 没有公开 Poll API 或 manager composition/lifecycle API。CORE-007 候选的 `uim_core_poll_step` 是私有符号，依赖内部 Timer、Operation、Handle Registry、Event Queue 对象。让独立 `platforms/simulation` 直接 include `core/runtime/*_internal.h` 并链接私有符号会形成未经确认的内部耦合；反之新增公共 ABI 又属于重大架构/ABI 决策，不属于本候选六个 L-B 切片的默认权限。

因此 HAL-002 候选明确依赖维护者先选定集成 seam：

1. 批准一个稳定、最小的 Host-facing Core 驱动接口及其公共 ABI/兼容策略；或
2. 批准明确限定于仿真宿主的 private bridge 归属/构建方式及其非稳定性边界。

未作此决定前，HAL-002 可以完成双实例的 lifecycle/clock/scheduler harness 设计验证，但不能声称已驱动 Timer/Operation/Poll 或实现可移植 Runtime Host；任何需要扩写 CORE-007 精确路径或修改 `include/uim/core.h` 的方案都需单独契约与授权。此项是接口决策阻塞，不通过假定、链接技巧或测试替身规避。

## 1. SIM-001 Virtual Clock

**产品目标/来源：**提供 Simulator 内可重复、可注入、单调递增的整数纳秒时间源，为后续 deadline 与 Core Poll 提供同一仿真时间域。来源为 D3/D5、任务 `SIM-001` 及 `SIM-004` 对 `SIM-001` 的正式依赖；没有已批准的跨重启时间语义或时钟 ABI。

**候选接口与行为：**私有 C++17 `uim::sim::VirtualClock`；构造时给定初始 `uint64_t now_ns`，只读 `now_ns()`；`advance_to(target_ns)` 仅允许 `target_ns >= now_ns`，回退返回 `ClockRegression` 且不改状态；同值推进合法；无墙钟读取、sleep、后台线程或自动增长。拷贝/移动语义需禁止别名破坏单调状态，建议不可拷贝、不可移动并由唯一 Scheduler/Host 所有。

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

**候选接口与行为：**私有 C++17 `IndexedEventHeap(capacity)`；`schedule(deadline_ns, payload, out_token)`、`cancel(token)`、只读 `peek()`、`pop()`。容量创建时固定，超容返回 Full；每个槽使用 slot+generation token，取消/弹出后 token 失效，代次耗尽显式返回 Exhausted，不回绕。排序候选为 `(deadline_ns, insertion_sequence)`，同 deadline FIFO；序号耗尽显式失败。Heap 不推进时钟、不调用 callback、不拥有 Core Event/Operation payload。候选 event payload 为不可变 `uint64_t event_key`（由调度器/Host 映射），避免 `std::function` 的隐藏分配和借用指针寿命。

**精确候选写集：**

- `simulator/kernel/indexed_event_heap.hpp`
- `simulator/kernel/indexed_event_heap.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_indexed_event_heap.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**不实现 Scheduler/DES 回调、Core Poll、全局顺序 oracle、随机生成、取消后的业务副作用或跨模块重构。

**资源/生命周期：**在构造时一次性分配恰好 `capacity` 个节点与索引数组（或同等可证明不增长的定长存储）；仅调用 `vector::reserve` 而允许容器后续增长不满足本约束。每个 token/payload 固定宽度；操作最坏 `O(log capacity)`、peek `O(1)`；无增长式容器、无隐藏 payload 分配。容量/字节乘法溢出和分配失败在创建时失败。

**可执行验收：**0/1/N/N+1 容量、同刻 FIFO、deadline 排序、任意 heap index 取消后 heap/index 正确、已取消/旧 generation token 拒绝、序号与 generation 耗尽、重复取消、容量无增长；本候选没有 reschedule API，不验收事件重排。strict C++17、ASan/LSan、UBSan、确定性重复向量。

**影响/依赖/风险：**不影响 C ABI；依赖 SIM-001 仅由 SIM-003 共同组合，SIM-002 本身不持有 Clock。**同刻新事件的因果闭包语义未在原规范冻结。**FIFO 插入顺序是可测试候选，不自动宣称满足可能要求的 phase/delta 规则；若后续恢复原规范与此冲突，停止扩展 Scheduler 语义并先解决该决策。

## 3. SIM-003 Event Scheduler

**产品目标/来源：**组合 Virtual Clock 和 Indexed Event Heap，提供确定、有界的 schedule/cancel/peek/pop-due 机制；来源为任务 `SIM-003`、candidate `MVP-REQ-062/TC-CAND-062`（UNVERIFIED/NOT_RUN）、SIM-001/002 直接依赖。

**候选接口与行为：**`EventScheduler(clock, capacity)`；`schedule(deadline_ns,event_key,out_token)`、`cancel(token)`、`next_deadline()`、`pop_next_due(out_event)`。Scheduler 不执行事件 handler。pop due 时仅当 `deadline <= clock.now_ns()`；时间戳相同按 Heap 的 sequence 顺序；禁止把未来事件提前返回。Schedule 回调不得递归，因为无 callback。clock advance 由 DES loop 通过受控 `advance_to` 执行。

**精确候选写集：**

- `simulator/kernel/event_scheduler.hpp`
- `simulator/kernel/event_scheduler.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_event_scheduler.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**事件 callback 执行、世界模型/环境值、Core 私有对象操作、wall-clock 驱动、外部 HAL 调用、擅改 formal `REQ-062` 或 TC。

**资源/生命周期：**拥有 Heap、借用不可移动 Clock；Heap 固定容量。每次操作单一 heap op `O(log N)`；token 只在 scheduler 生命周期内有效；构造/析构顺序由 caller 保证。

**可执行验收：**schedule/pop/cancel 与 deadline 边界；在 now 前/同刻/未来事件的可见性；stable FIFO；多次 peek 无变更；heap full/sequence exhausted 错误稳定；Core/simulator 重复 seed 无关结果（此任务不使用 RNG）；strict C++17 和必要 sanitizer。

**影响/依赖/风险：**SIM-001+002；依赖 GATE-M0。私有 C++ API，不改产品 ABI。排序仅是候选语义；与 recovered spec 中 phase/delta 或同刻因果闭包不兼容时，不得继续声称 REQ-062 已实现。

## 4. SIM-004 DES Loop

**产品目标/来源：**提供可显式推进的离散事件循环，在 deadline 顺序下推进 Virtual Clock 并分发事件，供后续仿真 Runtime Host 集成。来源为任务 `SIM-004`、candidate `MVP-REQ-061/TC-CAND-061`（UNVERIFIED/NOT_RUN）、SIM-003 直接依赖及 D3 仿真优先方向。

**候选接口与行为：**dispatcher 是 `DispatchStatus (*)(uint64_t event_key, void *context) noexcept`；`run_until(end_ns, max_events)` 返回 `{status, events_dispatched}`。每轮先 `peek next_deadline`；若无 deadline 或 deadline 大于 `end_ns`，推进 clock 到 `end_ns` 并返回；否则先检查剩余事件预算，再推进 clock 到该 deadline，调用 `pop_next_due` 取得事件，计数加一后同步调用 dispatcher。不得先弹出未来事件。dispatcher 不得阻塞、递归进入 DES loop 或抛异常；返回失败时事件已消费、计数包含此次调用、clock 保持在该事件 deadline，DES 返回失败而不自动重放。预算耗尽时返回 `BudgetExhausted`，clock 保持当前值、未弹出的事件保留；同一时间出现 N+1 事件时不静默丢弃。dispatcher 在处理期间新增同刻事件时按 Heap 新 sequence 排在已存在同刻事件之后，由本次剩余预算决定是否继续处理。

**精确候选写集：**

- `simulator/kernel/des_loop.hpp`
- `simulator/kernel/des_loop.cpp`
- `simulator/kernel/CMakeLists.txt`
- `tests/simulator/test_des_loop.cpp`
- `tests/simulator/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**宿主睡眠/真实时间、自动 Core poll、隐式无界 drain、Core 生命周期管理、随机源/场景系统/世界模型、变更正式排序语义。

**资源/生命周期：**每次运行上限 `max_events`，固定 Heap 容量；无任务创建/动态线程；借用 Scheduler/Clock/dispatcher 的生命周期须覆盖调用。

**可执行验收：**无事件、单事件、边界恰时、多个同刻事件、dispatcher 新增同刻事件、预算 0/N/N+1、run_until 终点无事件时推进至 end、预算耗尽保留未弹事件、回调失败事件消费/计数与 clock 状态、重复运行结果、deadline/sequence 边界；strict C++17、Debug、ASan/LSan、UBSan。该任务只验 DES 机制，不声称 100-Core 场景完成。

**影响/依赖/风险：**SIM-003；候选 REQ-061/TC-CAND-061 尚未授权/可执行。callback 失败后不重放语义是重要候选决策，需评审批准；若维护者不接受，应在实施前修订契约。

## 5. HAL-001 Clock/Timer HAL（Simulation Adapter）

**产品目标/来源：**为仿真 Host 提供 Virtual Clock 的只读单调时间和有限的唤醒 deadline 接口，使 Host 可把 Core 下一 wake deadline 排入 SIM Scheduler；来源为正式 HAL-001 `MVP-REQ-064/TC-CAND-064`（来源 UNVERIFIED、测试 PROPOSED_NOT_RUN）、D5 与依赖 CORE-007/SIM-004。

**候选接口与行为：**仿真专用 C++ adapter `SimulationClockTimerHal`，借用 VirtualClock 与 EventScheduler；`now_ns()` 只读当前虚拟时间；`arm_wake(deadline_ns, owner_key)` 为指定 Host key 设置/更新一个唯一 wake event；`disarm_wake(owner_key)` 幂等取消；deadline 已到/早于 now 时调度为当前时刻可运行事件，回拨拒绝。它不访问真实 timer/peripheral、不休眠、不调用 Core Poll，不定义公开 C ABI。每 Host 最多一个 wake event；owner key 在 adapter 生命周期内不复用，或若采用 slot generation，则旧 token 必须在失效后拒绝；新 deadline 替换旧事件且旧 token 无效。多个 Core 的 deadline 分别排队，不在 HAL-001 内聚合；由 HAL-002 选择并驱动最早 deadline。

**精确候选写集：**

- `platforms/simulation/clock_timer_hal.hpp`
- `platforms/simulation/clock_timer_hal.cpp`
- `platforms/simulation/CMakeLists.txt`
- `tests/platforms/test_simulation_clock_timer_hal.cpp`
- `tests/platforms/CMakeLists.txt`
- 根 `CMakeLists.txt`

**不允许：**修改 `include/uim/core.h`、真实平台 HAL、设备 Core 内部、通用 OS timer、sleep、外部 Runtime Host、Core manager ownership；不将模拟时钟称为真实时钟验证。

**资源/生命周期：**预先配置最大 Host 数；每 Host 最多一个 wake slot，容量耗尽显式返回；持有 Scheduler/Clock 借用引用，Host 生命周期终止时 disarm；无动态扩容。

**可执行验收：**clock 值与 Scheduler 一致；owner key 在该 HAL 实例中唯一；多 Host 隔离；相同 Host 更新/取消后旧 token 失效，重建时不误命中旧 wake；过期 deadline 立即可调度；容量满、未知 owner、重复 disarm、代次耗尽；同一 timestamp 的多个 Core wake 均保留独立事件；wake 执行/取消只发生一次；不依赖 wall clock；strict C++17 与 sanitizer。

**影响/依赖/风险：**SIM-004/CORE-007。当前 CORE-007 只定义 private next-wake result，不定义 HAL 的注册/更新调用；如何从 Host 收集每个 Core 的 deadline 仍依赖 HAL-002 接口 seam 决策。HAL-001 单独不构成 Core Timer 驱动或正式 HAL ABI。

## 6. HAL-002 Runtime Host

**产品目标/来源：**仿真侧以统一所有权管理 Core 实例的创建、同步启动/停止、Poll 调度、事件分发和安全销毁，并由 DES 虚拟时间驱动；来源为正式 HAL-002 `MVP-REQ-065/066` 与 candidate `TC-CAND-065/066`（来源 UNVERIFIED/NOT_RUN）、D3/D5、依赖 CORE-007/SIM-004。目标是最小单机仿真 harness，不宣称生产 Host 或 100 实例验收。

**候选接口与行为：**`SimulationRuntimeHost` 接收已决定的 Core Host seam、`DesLoop` 与 `SimulationClockTimerHal`；`add_instance(config)` 创建一个 Core context；`start/stop` 仅通过批准 seam 调同步生命周期；`run_until(time, budget)` 驱动每个 ready instance 的有限 poll step，将 core wake 纳入 DES scheduler；Core 事件与 Operation completion 由消费方显式 ack，所有调用按实例串行；停止时 disarm wake、取消/排空可安全状态、销毁 manager 与 Core，销毁失败保留对象并返回错误。跨 Core 未定义全序。

**精确候选写集：**

- `platforms/simulation/runtime_host.hpp`
- `platforms/simulation/runtime_host.cpp`
- `platforms/simulation/CMakeLists.txt`
- `tests/platforms/test_simulation_runtime_host.cpp`
- `tests/platforms/CMakeLists.txt`
- 根 `CMakeLists.txt`

如经评审证实该集成必须修改 Core/public ABI 或 CORE-007 列外路径，应停止 HAL-002 实施，另行提交接口决策和授权；不得自行扩大写集。

**不允许：**改 `core/**`/`include/uim/core.h`/Simulator 产品逻辑、增加产品真实异步 worker、硬件操作、网络/Provider/World、绕过 GATE-M0、修改正式 REQ/TC/DAG 或宣称正式验收。

**资源/生命周期：**每实例固定配置 memory/manager/event/timer/operation 上限；超过实例数/预算明确失败。Borrow 与 owner 单实例隔离；异常/部分创建按逆序 rollback；关闭/停止不得遗失待处理 completion 或伪报取消成功。Host 不复制 Core-owned payload/result。

**可执行验收：**0/1/多个实例隔离；生命周期正常/部分创建失败/停止后销毁；确定虚拟时钟推进、Timer deadline 驱动 poll；Event/Operation completion 不丢不重复且由显式消费释放；队列满/backpressure；预算耗尽与 next wake；一个实例失败不污染其他；重复相同输入结果一致；无 wall clock/sleep；strict C11 Core + strict C++17 host 集成、Debug Core CTest、ASan/LSan、UBSan、必要 ABI probes、CI 与独立评审。

**依赖/风险：**正式依赖 CORE-007、SIM-004、GATE-M0 保留。现有 Core 无公开运行/poll/manager assembly API，而 CORE-007 是 private helper，因此这是当前六项中唯一已识别的重大阻塞设计问题。HAL-002 在 Host seam、manager 生命周期和错误/回滚行为获维护者决定前为 **CONDITIONAL BLOCKED**，不属于可直接实施的六切片授权集合。不能单凭当前源码证明该接口可在六条候选路径内实现。

## 7. 独立评审与候选验收边界

每个任务需分别由未编写该契约的评审者检查来源与权限边界、真实依赖、路径完整/最小、时间确定性、固定资源、生命周期、失败/溢出、跨层所有权、测试可执行性及与正式 ABI/REQ/TC 的区分。评审通过只确认提案质量，不授予实现权限。

2026-12-13 两位独立评审者分别检查 SIM-001..003 与 SIM-004/HAL-001/HAL-002 及 M0 缺口分析；第一轮发现并推动修复 SIM-004 的未来 deadline 弹出顺序与 Heap 固定存储/未提供 reschedule 的表述，第二轮推动明确 dispatcher 错误计数、formal write path 差异、HAL-001 owner/token 与多 deadline 测试、HAL-002 条件阻塞以及 M0-A01/A03/A02/A04 的分类。修订后结论：

| 任务 | 独立候选设计评审 | 尚需维护者决策/边界 |
|---|---|---|
| SIM-001 | PASS | 会话内单调时间，不承诺跨重启 epoch |
| SIM-002 | PASS | 同刻 FIFO/phase-delta 须与恢复的原规范核对；正式 write path 不含 tests/root CMake |
| SIM-003 | PASS | 同刻因果闭包仍 OPEN；正式 write path 不含 tests/root CMake |
| SIM-004 | PASS | callback 失败不重放、同刻新增事件顺序须批准；正式 write path 不含 tests/root CMake |
| HAL-001 | PASS（候选仿真 adapter） | 不构成 Core Timer 驱动；owner deadline 接线取决于 HAL-002 seam；正式 write path 不含 tests/root CMake |
| HAL-002 | BLOCKED（条件阻塞已识别） | 先选公共 ABI 或仿真限定 private bridge，另补精确接口契约/授权；当前不能承诺 Core+Simulator+HAL 闭环 |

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
- **M0-A05：**时间 schema 与 C `uint64_t` 间 clock domain/epoch/uncertainty 映射未知，涉及公开 ABI/跨表示语义；在 HAL/时间扩展前做一个最小 ADR/规范决策，未批前不推断跨重启可比较。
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
