# CORE-002 内存契约与首批实施范围候选

状态：**待维护者批准具体契约与实施范围**。2026-12-03 M1 阶段决议已批准准备本包及阶段执行方式，未批准下列产品文件写入或 CORE-002 实现。正式 CORE-002 仍 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`；本文不改变 registry、task YAML、source_manifest 或 M0/M1/L-C。

## 1. 输入与直接依赖

- 准确输入：UIM main `f5c046a48bae3d48ef7da9cf5bd72b0b80a8e9d3`（PR #29）；其中 `include/uim/core.h` 的 v1 ABI、`core/runtime/device.c` 的实际生命周期及总预算账本。
- 需求：MVP-REQ-006（有界内存）；REQ-001/003（Core 独立、多实例隔离）为不回归条件。CORE-002 正式任务只引用 REQ-006/TC-CAND-006，本文不改其状态或映射。
- 契约：现有 `CONTRACT-001-lifecycle-candidate.md` §2/§3 的配置、Allocator、预算、所有权和外部串行；`TEST-001-core-candidate.md` P1–P3。本文件是其对象池局部补充候选，不声称历史原文或全项目冻结。
- DAG：CORE-002 依赖 CORE-001 与 GATE-M0；CORE-001 已有合并产品与组件证据，未等于正式 ACCEPTED。必须由本包批准明确应用阶段 L-A/L-B 例外，不删除 GATE-M0，不伪造 READY 或 MAEF 凭据。
- 首片不等待 CORE-003 generation；CORE-003/004、资源 Registry 可在本池基础上分别设计。本文不提前实现公共安全句柄或异步操作。

## 2. 目标及不变的公共边界

交付一个由存活 Core 实例拥有的固定容量私有对象池组件。容量 N、对象尺寸和对齐来自调用该私有组件的模块/profile；测试取 N=1、3、8 等边界，不把它们设成产品全局阈值。组件本身是供后续 Runtime 使用的真实产品库，独立经私有接口测试；**不为了给当前 init 制造失败路径而在 init 中自动建立无用途池**。

不修改 `include/uim/core.h`、现有公共结构、错误值或函数签名；不使用 config reserved 字段偷传池配置；不暴露 arena 布局。内部统计和池接口不构成稳定公共 ABI。当前 init 仍可无动态申请；C2/C5/C6-init-failure 保持 N/A，直到后续确实需要 init 运行资源。

pool/context 的私有调用者借用 owner；owner 成功销毁后所有池别名失效。有效 pool/config/stats 指针属于调用前提，接口不承诺检查任意无效或悬空指针。

同一 owner 及其池的所有操作外部串行、不得重入。不同实例没有可变共享状态；共用外部 allocator/context 时，由调用方负责其并发和 backing storage 容量。

## 3. 数据、内存和预算模型

每个 `uim_core` 的私有状态保存：已复制 allocator/context、`budget_used`、池链表头和生命周期状态。池由下列有界部分构成：池元数据、每槽空闲链索引、每槽已分配标记，以及 N 个对象槽。元数据记录 owner、N、object_size、alignment、stride、live_count、free_head、原始分配地址/size/alignment、owner 链表链接。

推荐一池一次 backing allocation；元数据、索引、标记和 payload 都在该块中，通过经检查的布局计算取得偏移。不使用隐藏的 malloc、C++ 容器或 OS API。控制块使用 create 的原有一笔分配；池 backing storage 使用同一 owner 的 allocator 函数表和 context。

预算是**当前存活请求字节**，不是对象 payload 数量：

```text
budget_used = sizeof(current uim_core) + sum(live pool backing request sizes)
remaining = instance_budget_bytes - budget_used
```

池保留整块容量时，空槽也占预算；取还槽不再次扣/退 backing budget。关闭池才释放该块并退回对应请求字节；控制块直到 Core destroy 才释放。统计另含对象 live_count/high_water，不能把 payload 占用重复计为物理申请。

实现须把当前 `device.c` 中仅接受 `budget_used == sizeof(core)` 的销毁前提改成经池清理后确认账本归零（减去控制块）；不得保留旧判断导致所有池 owner 无法销毁。预算检查采用 `requested <= budget - used`，先验证 `used <= budget`；所有 `size_t` 与 `uint64_t` 转换先证明可表示，不依赖截断。live_pools/live_objects/high_water 的递增和合计同样先检查 SIZE_MAX；失败保持旧统计，统计不得静默回绕。

### 布局与对齐

1. N、object_size 均非零；N 能作为 size_t 索引，保留 `SIZE_MAX` 为 free-list 终止哨兵。
2. 首片仅接受实际 C11 基本对象支持的对齐：1 及当前 target 的 `_Alignof(char/short/int/long/long long/void */float/double/long double/max_align_t)` 去重后的值；还要求 backing alignment `_Alignof(max_align_t)` 能被 requested alignment 整除。其他值（含 0 和超对齐）明确拒绝，不假定任意整数或所有有效对齐均为二次幂。
3. stride 为 object_size 向 requested alignment 取整，payload offset 同样取整；每个加法、取整加法、`N * stride`、`N * sizeof(size_t)`、元数据叠加都先检查 SIZE_MAX；不得先计算后检查回绕。
4. backing 请求对齐为 `_Alignof(max_align_t)`；allocator 返回错位地址时不写该块，通过原 size/alignment 立即配对释放，owner 账本和池输出保持原值。
5. 正常成功的槽满足 `address % alignment == 0`；slot stride >= object_size，元数据与对象不重叠。支持 target/自然布局逐 target 验证。

## 4. 私有接口候选

计划文件 `core/runtime/memory_internal.h`，仅产品 Core 与专用测试 include；不安装到公共 include 路径。接口名称可在实现中作普通调整，语义不得改变。

```c
/* declarations only; NOT implemented by this candidate document */
typedef struct uim_pool uim_pool_t;
typedef struct uim_pool_config {
    size_t capacity, object_size, alignment;
} uim_pool_config_t;
typedef struct uim_memory_stats {
    uint64_t budget_bytes, committed_bytes;
    size_t live_pools, live_objects;
} uim_memory_stats_t;

uim_status_t uim_pool_open(uim_core_t *owner,
                          const uim_pool_config_t *config,
                          uim_pool_t **out_pool);
uim_status_t uim_pool_take(uim_pool_t *pool, void **out_object);
uim_status_t uim_pool_release(uim_pool_t *pool, void **inout_object);
uim_status_t uim_pool_close(uim_pool_t **inout_pool);
uim_status_t uim_core_memory_stats(const uim_core_t *owner,
                                   uim_memory_stats_t *out_stats);
```

私有实现可另设 checked layout、owner allocate/free 和 owner pool 清理 helper。不得以测试专用导出修改公共 ABI。测试需要的控制块尺寸由私有头中的实际类型 `sizeof` 得到，或 allocator 请求日志观测，不新增公共 storage-size 函数。

## 5. 操作和错误契约

|操作|前置、成功及所有权|失败、重复及不变量|
|---|---|---|
|open|owner 有效且为 CREATED/READY/RUNNING/STOPPED；输出槽有效并初始 NULL；完整校验后申请 backing，加入 owner 链表并发布池|非空输出槽 `OUTPUT_NOT_EMPTY` 且保留；NULL/零容量/不支持对齐/布局溢出 `INVALID_ARGUMENT`；owner 非法状态 `INVALID_STATE`；预算不足 `BUDGET_EXCEEDED` 且不调用 allocator；返回 NULL `OUT_OF_MEMORY`；错位 `INTERNAL` 且配对释放。失败不增加预算或链接半成品|
|take|有效池、有效且为 NULL 的输出槽；从 free-list 取一槽，live_count++，清零 object_size 字节后返回；该对象存活至 release|容量耗尽 `OUT_OF_MEMORY`（池不扩容）；非空输出 `OUTPUT_NOT_EMPTY`；NULL 参数 `INVALID_ARGUMENT`；失败保持输出 NULL、已有对象和统计不变|
|release|有效池和非空对象槽；必须恰等于该池一个当前已分配槽的首地址；成功清零 object_size、归还槽，live_count--，外层槽置 NULL|NULL inout 参数或 `*inout==NULL` 返回 `INVALID_ARGUMENT`；非槽首/跨池/当前空闲槽返回 `INVALID_ARGUMENT`，不清零、不改统计/输出，不调用 allocator；对已释放裸指针再次使用是调用方错误，不能保证识别复用后的陈旧别名|
|close|无 live objects；从 owner 链表移除，拷贝释放元数据，再按原请求 size/alignment 释放 backing、退预算并置 NULL|NULL inout 参数 `INVALID_ARGUMENT`；`*inout==NULL` 返回 OK；live_count>0 返回 BUSY，保留池/所有对象/预算；拒绝必须不释放|
|stats|存活 owner，输出有效；返回当前预算、已提交字节和 live 计数|NULL 参数 `INVALID_ARGUMENT`；统计借出，不转移所有权|

验证 release 时不得解引用任意外部地址，不得对不同 C 对象指针做减法/关系比较；可用有界逐槽指针相等比较定位首地址（O(N)，无需额外公开句柄）。内部空闲链和已分配标记确保直接 double release 被拒绝。测试非法地址采用存活测试对象、其他存活池槽和本池对象内部地址；不通过解引用悬空地址制造 UB。

对象复用后旧裸指针与新对象相同地址的问题无法由本池检测；跨池 backing 被释放又重用时亦不承诺识别陈旧别名。CORE-003 后续用 slot+generation+实例域解决逻辑陈旧句柄，**不得宣称 CORE-002 已提供代次安全、密码身份或 UAF 检测**。池结构与接口保留槽索引和占用状态，避免妨碍后续 generation 表。

## 6. Core 销毁与真实故障回收

- `uim_core_destroy` 保持现有状态矩阵：RUNNING 拒绝，瞬态 BUSY，CREATED/READY/STOPPED/已清理 FAILED 允许进入清理检查。
- 若任一池仍有 live objects，返回 BUSY，Core 句柄、所有池和统计不变；不先关闭其他空池造成部分销毁。先完整预检，再关闭空池，最后释放控制块并将外层 Core 句柄置 NULL。
- 空池由 owner 销毁路径自动回收；所有 pool 别名在成功 Core destroy 后失效。私有调用方不得使用它们。
- 创建多个池时第 k 个真实 backing 申请失败，只回收本次取得的资源，已经存在的池/对象保持有效。该一块布局没有半途中第二次申请；不伪造多阶段回收测例。
- 未来 init 真正创建队列等必要资源时，按实际申请顺序登记所有权，失败逆序回收并进入 FAILED；那一批再激活 C2/C5/C6-init-failure。CORE-002 不改动无用途的 init 分配策略。

## 7. 精确实施范围候选（批准后才可写产品文件）

|准确路径|目的|
|---|---|
|`core/runtime/memory_internal.h`（新增）|私有 pool/config/stats、owner budget helpers 声明|
|`core/runtime/memory.c`（新增）|布局检查、池、账本与销毁预检实现|
|`core/runtime/device_internal.h`|owner 池链接及账本字段|
|`core/runtime/device.c`|控制块预算统一 helper、先预检后清理的销毁集成|
|`core/CMakeLists.txt`|将 memory.c 加入真实 uim_core 产品库|
|`tests/core/test_memory.c`（新增）|P1–P3、生命周期集成及真实 backing 故障注入|
|`tests/core/test_device_lifecycle.c`|仅 CORE-001 已列边界补强及不回归|
|`tests/core/CMakeLists.txt`|新增 test_core_memory/core_memory；为专用测试设置私有 include|

不需要修改根 CMake（已有默认 Core/tests 子目录），也不修改公共 `include/uim/core.h`。不授权整个目录通配、正式 YAML、REQ/TC、source_manifest、Schema、门禁、实验代码或 Simulator 产品实现。发现必须扩展路径时集中报告准确新增路径和原因，不自行扩权。

CORE-001 补强的实际产品写集仅 `tests/core/test_device_lifecycle.c`；如该测试需要私有 include 以查询真实控制块尺寸，仅 `tests/core/CMakeLists.txt` 增加该 target 的私有 include 路径。补强覆盖：同一 allocator/context destroy→recreate、资源归零、预算恰好控制块/少1、NULL API、错位返回后同 size/alignment 配对释放、B RUNNING 时 A create 失败而 B 不变。不得向现有公共 ABI 加测试 getter。

现有根 CMake、公共头与 C/C++ ABI 探针作为只读回归输入。授权登记、审批包摘要和既有知识/证据更新按阶段已批准文档范围处理，不算新增产品接口写权。

## 8. 精确测试与执行计划

当前状态：**测试设计完成；test_memory.c/target/core_memory 尚不存在，不能执行，NOT_RUN；既有 CORE-001 测试确实存在，历史通过不代表本候选实现通过。** 实现后独立 reviewer 先核实收集到 core_memory 和真实 uim_core 链接，再执行：

```sh
cmake -S . -B <fresh-external-build> -DCMAKE_BUILD_TYPE=Debug -DUIM_BUILD_CORE_TESTS=ON
cmake --build <fresh-external-build> --target test_core_memory test_core_lifecycle test_core_abi_c test_core_abi_cpp
ctest --test-dir <fresh-external-build> --output-on-failure --no-tests=error -R '^core_(memory|lifecycle|abi_c|abi_cpp)$'
```

|用例|输入与执行|必须断言/失败判定|
|---|---|---|
|P1 容量与复用|分别 N=1/3/8；逐槽写不同字节，取 N，再取 N+1；释放一槽再取|N 个不同且对齐的槽；N+1 明确 OOM、输出 NULL、已有字节不变；复用只改变已释放槽，live_count<=N；close 有对象 BUSY，归还后释放恰一次|
|P2 算术/对齐|N/size 为0、alignment=0/不支持值；SIZE_MAX 乘法/取整/总和边界；每个支持对齐|无效/溢出在 allocator 调用前拒绝；所有合法地址/stride 满足对齐，错误输出/账本不变；错位 allocator 返回后没有写 backing 且配对释放|
|P3 预算与隔离|由真实分配日志/checked layout 得到控制块+池总请求；预算相等/少1；两个 owner；各真实 backing 申请返回 NULL|等预算成功、少1拒绝且不申请；失败不加账；A 失败/关闭不改 B 的状态/对象/账本；最终每 context 的分配释放完全配对且零存活|
|P4 非法释放|跨池存活槽、池外存活对象、槽内部地址、已空闲槽、NULL|精确 INVALID_ARGUMENT，原对象/池/统计/句柄不变，allocator无多余释放；ASan/UBSan无非法访问|
|P5 生命周期|CREATED/READY/STOPPED owner 分别持空池或活对象；RUNNING destroy|空池自动配对回收；活对象 BUSY且没有部分回收；归还后可销毁；RUNNING原行为不变；同 allocator/context 可重新创建|
|C 补强|按 §7 CORE-001 补强清单执行|精确预算边界、所有NULL错误、错位安全释放、B运行隔离真实可观察；C2/C5/C6-init-failure仍N/A，不将其计通过|

Debug 严格警告、ASan+LeakSanitizer、UBSan 分别在新目录构建；C/C++ flags 和 link flags 都启用对应 sanitizer，CTest 必须收集并运行上述四项。使用既有 product Core sanitizer CI（本阶段独立获批维护），不得仅以 Mesh job 通过替代。既有 C11/C++17 ABI 与 CORE-001 回归必须保留；真正支持的 target 分别记录自然布局和编译器。

每次结果绑定准确输入/实现 SHA、dirty 状态、命令、工具链、配置、退出码、原始日志 SHA-256、真实 allocator 请求与失败点。失败原件保留，修复后再跑；独立 Reviewer 不由实现者替代。

## 9. 集中批准请求与恢复点

维护者只需集中批准：**本候选 §2–§6 的私有内存契约、§7 八个准确产品路径及 CORE-001 补强、§8 验收/直接闭包作为首批 L-B 实施依据**。建议方案不修改公共 ABI，没有普通函数命名或容器算法需要再次选择。

本批准仍不构成公共内存 ABI 冻结、全 REQ006/TC-CAND-006 正式 ACCEPTED、CORE-003 授权或 M0/M1 放行。阶段 L-A 执行方式已经批准，不再请求同一批准。若审核发现公共语义或安全重大冲突，只升级该具体事项。

批准记录应绑定本文件最终 commit/SHA-256、main 输入 SHA 和八路径清单；接手先核对真实 PR/main/worktree、阶段有效期与产品PR计数、最新已批准本包摘要。未获此具体批准前继续文档/CI独立工作，不能从本候选文字推导产品写权。
