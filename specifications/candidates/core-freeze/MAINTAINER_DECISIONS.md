# CORE-001/002 维护者决策清单

状态：提交评审的决策请求；全部是待决，不是批准记录或生效契约。范围仅覆盖首批 Core 生命周期和有界内存。历史来源为助手草案，不等于维护者批准。

## 已确认方向：不重复请求批准

用户已明确确认：能力驱动、低功耗、分布式自治、硬件无关；设备自动发现实际能力并上报；先 Simulator、后适配真实硬件；Simulator 0.1 目标是在仿真中运行 100 个真实 Device Core 实例（不是 100 个 Mesh 节点）；C11 Core、C++17 Simulator、统一 C ABI 和 HAL；离云自治须受授权与资源预算约束；MVP 任务限只读、幂等、可合并；MAEF 独立；原文优先、重建规范须独立评审。原文见 [`UIM-historical-decisions-and-user-confirmations.md`](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#user_confirmed_d1_d9)。这些方向不是本清单的待决事项，也不等于量化接口契约批准。

## 待决事项

### D-01 生命周期状态及转换

- **问题/依据：** CONTRACT-001 §33（历史正文 1680–1698 行）给出 CREATED、INITIALIZING、READY、STARTING、RUNNING、QUIESCING、STOPPED、FAILED、DESTROYED；ARCH-001 v0.2 第 4.1 节另有运行时图。需确认首片的状态集合、合法转换、错误类别、重启路径和失败清理终态。来源：[CONTRACT-001 历史草案](../../history/recovered-chat-drafts/UIM-CONTRACT-001-v0-1-0-46bcd889.md)、[ARCH-001 v0.2](../../history/recovered-chat-drafts/UIM-ARCH-001-v0-2-0-1b88e95f.md)。
- **用户确认：** C11 Core 和低功耗方向已确认；具体状态机未确认。
- **选项：** A. 首片采用上述状态并冻结完整重启语义；B. 首片仅冻结 create/init/start/stop/destroy 必需状态，重启新 epoch 延后；C. 另提精简状态集。
- **推荐：** B；首片状态覆盖 CREATED、INITIALIZING、READY、STARTING、RUNNING、QUIESCING、STOPPED、FAILED、DESTROYED，但只批准一次创建到销毁的转换；重启用 destroy 后 create 表达。
- **影响/阻塞：** 决定错误码、对象销毁、测试路径及未来异步扩展。状态与转换表未定会阻塞 CORE-001 实现和可执行验收；完整重启语义不会阻塞首片。

### D-02 start/stop 请求与完成语义

- **问题/依据：** CONTRACT-001 §19.1（1170–1177 行）明确 `start` 和 `request_stop` 返回请求受理，实际状态由后续确认；§33 将 STARTING/QUIESCING 与完成分开。来源同上。
- **用户确认：** 未确认同步/异步语义。
- **选项：** A. 保留请求受理语义，并通过状态查询/事件确认终态；B. 将首片 start/stop 定义为同步完成，并排除未完成 HAL 操作。
- **推荐：** A，和历史设计一致；不能将请求成功记为 RUNNING 或 STOPPED。
- **影响/阻塞：** 影响返回值、事件/轮询模型、资源释放和取消测试。首片若暴露异步 HAL 请求则必须先定；若完全同步且没有未完成操作，后续异步状态可延后。

### D-03 create/init 职责

- **问题/依据：** CONTRACT-001 §19 的 C ABI 只有 `create`，而 §33 拆分 CREATED→INITIALIZING→READY；历史架构亦有 initialize/start 阶段。API 列表与状态机不一致。
- **用户确认：** 无额外确认；C ABI、可移植 Core 方向已确认。
- **选项：** A. `create` 只分配 opaque shell，显式 `init` 获取 HAL/Provider 等资源；B. `create` 内部完成 create+init，失败时原子清理。
- **推荐：** A，使初始化失败、重试、两实例隔离可直接测试；失败实例须可安全 destroy，不允许半初始化句柄进入运行态。
- **影响/阻塞：** 改变公共 C ABI、生命周期图及所有调用方。必须在 CONTRACT/任务定义批准后定型；若选 B，仍须明确失败的 out-handle 规则。

### D-04 实例存储、Allocator 与所有权

- **问题/依据：** CONTRACT-001 §18（1072–1119 行）定义 per-call `uim_allocator_t`、BORROW/COPY/TRANSFER 等所有权规则及独立预算；S1 实验使用调用方存储，不能代表正式 ABI。历史来源：[内存契约](../../history/recovered-chat-drafts/UIM-CONTRACT-001-v0-1-0-46bcd889.md)，[S1 Core](../../../experiments/mvp-s1/core/core.c)。
- **用户确认：** 低功耗、资源有界、硬件无关方向已确认；内存 ABI 未确认。
- **选项：** A. 每实例注入版本化 allocator 表；B. 将固定 arena 暴露为公共创建参数；C. allocator 表由平台提供、其首片实现可由 caller-owned 固定 arena 支撑。
- **推荐：** C。保留历史抽象边界，先用固定 arena-backed allocator 做确定性/无堆配置；每项配置、HAL 表、上下文、池块标记借用/复制/转移，避免 ABI 暴露平台特定分配策略。
- **影响/阻塞：** 决定头文件、跨 allocator free 安全、池容量、无堆测试和未来平台适配。allocator 接口与所有权须在编码前批准；具体 arena 布局可在实现时定，但不得变更公共 ABI。

### D-05 初始化失败及清理

- **问题/依据：** `create` 失败不得残留对象（CONTRACT §19.1）；MEM-001/002/009 要求分配失败可处理、allocator 匹配、失败转移不得双重释放（§18）。
- **用户确认：** 未确认重试策略。
- **选项：** A. 逐阶段逆序回收，失败后保留 FAILED 句柄供 destroy；B. 内部完整回滚，失败后句柄输出为空；C. 同实例允许重新 init。
- **推荐：** 依据 D-03 的拆分选择 A：释放本阶段已取得资源且仅一次，失败实例不可 start，只能 destroy；重试使用新实例。只有验证没有残留 callback/注册/池资源后才返回失败。
- **影响/阻塞：** 影响 API 输出句柄、错误报告、资源账本和注入测试。清理顺序与存活句柄规则必须在 CORE-001 前定；具体故障注入点可随实现细化。

### D-06 对象池容量与资源耗尽

- **问题/依据：** CORE-002 现为 Allocator/对象池任务，MVP-REQ-006 要求内存有界；CONTRACT MEM-006 为每设备独立预算，MEM-007 要求检查变长长度。
- **用户确认：** 资源有界方向已确认；数值容量和耗尽行为未确认。
- **选项：** A. 首片配置固定上限 N；超限返回明确容量错误；B. 动态扩容至总预算；C. 不实现池，先用 allocator 总预算。
- **推荐：** A，容量由该任务/产品 profile 给定，不在规范中臆定 N；第 N+1 次不改变已有对象，释放后可复用；检查乘加溢出、对齐和独立账本。
- **影响/阻塞：** 决定 CORE-002 行为、OOM/满池错误和测试断言。耗尽语义必须先定；目标 N 可在正式任务定义中按需求批准，无需维护者逐个审核普通常量。

### D-07 同实例并发约束

- **问题/依据：** CONTRACT §19.1 禁止并发/递归 `poll`；ARCH-001 v0.2 §3.4（284–295 行）规定实例隔离、不得多 poll，§12.4（1104–1106 行）提出设备级单写者、实例间并行。
- **用户确认：** 分布式/多实例方向已确认；线程安全细节未确认。
- **选项：** A. 所有同实例 API 外部串行，内部不加锁；B. 仅 poll 串行，其他并发由逐 API 规则定义；C. Core 内部同步并支持多线程调用。
- **推荐：** A，首片边界最清晰；不同实例不得共享可变状态，可并行推进。此项是从单写者模型对生命周期 API 的扩展，须维护者明确批准，不称为历史已批准规则。
- **影响/阻塞：** 决定同步开销、线程安全声明及测试模型。至少须明确调用边界后才能冻结 ABI；完整并行性能不阻塞首片。

### D-08 destroy 合法状态与重复调用

- **问题/依据：** CONTRACT §19.1（1177 行）称 destroy 释放“已停止设备”；§33（1695–1696 行）允许 STOPPED 和 CREATED destroy，文本冲突。§19.3（1193 行）禁止成功销毁后仍有回调。
- **用户确认：** 无。
- **选项：** A. CREATED/STOPPED/资源清理完毕的 FAILED 可 destroy；运行/转换态返回状态错误或 BUSY；B. 所有状态必须经显式 stop 才 destroy；C. destroy 自动请求 stop 并等待。
- **推荐：** A；RUNNING/STARTING/INITIALIZING/QUIESCING 不能直接释放仍在使用的资源。对已释放裸指针重复 destroy 不承诺幂等；需用有效的外层安全句柄验证重复释放。
- **影响/阻塞：** 直接决定释放路径、错误码和 use-after-free 风险。允许状态及未完成操作处理必须在 CORE-001/002 前批准。

### D-09 异步取消与销毁时资源释放

- **问题/依据：** CONTRACT §31–32（1568–1674 行）区分 ACCEPTED、CANCEL_REQUESTED、COMPLETED、CANCELLED、OUTCOME_UNKNOWN；§19.3 要求销毁后不再回调。CORE-006 负责异步能力，CORE-001/002 不应吞并其实现范围。
- **用户确认：** 无；D6 的断云自治不批准具体异步 API。
- **选项：** A. 首批不提供异步 Core 操作；B. 有 pending 时 destroy 返回 BUSY，调用方等终态后再销毁；C. Core 内部提供取消并等待屏障。
- **推荐：** A+B：首批只冻结“销毁前已静默”的规则；如 HAL 产生未完成引用，destroy 返回 BUSY，不能误报取消成功。真正取消/超时/UNKNOWN 与有界等待放 CORE-006/HAL 专项决定。
- **影响/阻塞：** 如果 CORE-001/002 会持有异步操作，B 的安全规则必须先明确；取消算法、超时及 API 不阻塞同步首片。

### D-10 迟到完成安全

- **问题/依据：** ARCH-001 v0.2 §3.4 要求旧设备回调安全失效；CONTRACT §19.3（1193 行）要求注销、代次或安全完成屏障，不能检查已释放裸指针。CORE-003/006 涉及代次/异步。
- **用户确认：** 无。
- **选项：** A. 在 CORE-001/002 内实现 generation token/control block；B. 首批禁止会产生晚到回调的异步操作，并要求销毁完成有同步静默证明；后续 CORE-003/006 再定义 token。
- **推荐：** B，避免提前实现后续 handle/async 契约；未来接口必须使旧 token 在访问实例内存前被安全拒绝。
- **影响/阻塞：** 有异步回调的 HAL/Provider 接入被阻塞，直到 CORE-003/006 契约和测试批准；纯同步 Core 首片不因此阻塞。

## 维护者可一次性给出的决议

逐项确认 D-01…D-10 的 A/B/C 选择或修订文本；将决定绑定到本 PR 中候选版本及摘要。已确认的 D1–D9 方向保持不变，不应被本次状态机/allocator 选项重新打开。内容批准后再更新正式契约/任务及来源记录；本清单本身不改变 source manifest、任务状态、ABI 或门禁。
