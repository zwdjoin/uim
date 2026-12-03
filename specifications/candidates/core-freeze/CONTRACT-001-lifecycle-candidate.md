# CONTRACT-001 候选：Core 首批生命周期、ABI 与内存所有权

状态：依据 2026-12-03 维护者决议修订的候选；维护者已批准本版本作为 CORE-001 单批实现依据，尚未作为全项目永久冻结的公共 ABI。历史来源：`specifications/history/recovered-chat-drafts/UIM-CONTRACT-001-v0-1-0-46bcd889.md`。历史 §19.1 与 §33 对 create/init、请求/完成及 CREATED 销毁存在差异；下文为依批准方向形成的最小首片契约，不宣称历史原文。维护者决议及本批授权见 [决议记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-device-core-maintainer-decision) 与 [CORE-001 批准记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-core-001-batch-authorization)。

## 1. 适用范围和并发

CORE-001 覆盖一次 create → init → start → request_stop → destroy 生命周期、查询状态、失败回收及多实例隔离。STOPPED 不支持同实例重启；重新运行需 destroy 后重新 create。首片不包含 HAL 异步操作、异步取消、事件循环、代次句柄、Provider Registry、Virtual HAL、网络、任务系统、公共时间/deadline/Timer 或完整对象池。

同一实例所有 API 由调用方串行调用，不得重入；Core 不承诺该实例线程安全。多个实例的可变状态/预算必须隔离并可交错推进。跨实例并行仅在调用方提供的 allocator/HAL/context 也满足并发约束时成立。首批生命周期动作可同步完成，但 start/request_stop 返回成功只代表请求受理；实际状态以 get_state 为准。

## 2. 状态转换矩阵（候选）

本候选给出首批确定的错误值和映射；只有候选获批后才固定 ABI。`OK` 不表示 start/stop 已达到目标状态。因首片操作同步，成功调用返回前可能已经完成，调用方仍查询状态。

|操作|合法输入状态|受理后/成功完成|失败状态/返回语义|资源与所有权|重复/非法规则|
|---|---|---|---|---|---|
|create(config, allocator, out)|无实例；out 必须是有效地址，且调用方已初始化 `*out=NULL`|成功：输出唯一句柄，CREATED|空输出槽以外的非法参数返回 INVALID_ARGUMENT；ABI 版本/大小不支持返回 ABI_MISMATCH；非空输出槽返回 OUTPUT_NOT_EMPTY 且原值不变；控制块预算不足返回 BUDGET_EXCEEDED，分配器返回 NULL 返回 OUT_OF_MEMORY；失败不发布半有效句柄|Core 分配并计费实例控制块；allocator 函数表按值复制，context 借用至 destroy 返回；配置标量按值复制|out 为 NULL 不可调用；不得清空/覆盖调用方已有句柄；非空槽必须先由调用方安全处置后再 create|
|init(handle)|CREATED|先 INITIALIZING；成功 READY|实际运行上下文超出剩余预算时返回 BUDGET_EXCEEDED；allocator 返回 NULL 返回 OUT_OF_MEMORY；已取得资源逆序释放，句柄进入 FAILED；不能 start|句柄保持有效；Core 控制块保留供安全 destroy；Core 取得的初始化资源逐项最多释放一次|仅允许一次；重复 init 返回 INVALID_STATE，状态不变|
|start(handle)|READY|请求受理后 STARTING；同步完成 RUNNING|CORE-001 不在 start 中获取额外资源；成功路径返回 OK。非法状态返回 INVALID_STATE；内部不变量破坏返回 INTERNAL 且状态 FAILED|已初始化运行上下文保留至停止/destroy|READY 只可调用一次；重复 start、STOPPED start、FAILED start 返回 INVALID_STATE|
|request_stop(handle)|RUNNING|请求受理后 QUIESCING；同步完成 STOPPED|CORE-001 不在 stop 中获取额外资源；非法状态返回 INVALID_STATE；内部不变量破坏返回 INTERNAL 且状态 FAILED|成功 STOPPED 时运行期资源已静默；实例控制块保留至 destroy|STOPPED 重复 stop 返回 OK（幂等，无状态变化）；CREATED/READY/FAILED 返回 INVALID_STATE；内部瞬态 QUIESCING 返回 BUSY|
|get_state(handle, out)|任一仍存活的 CREATED/INITIALIZING/READY/STARTING/RUNNING/QUIESCING/STOPPED/FAILED|返回瞬时逻辑状态|无效参数返回 INVALID_ARGUMENT；不改变资源|借出状态值，不转移所有权|销毁成功后裸指针失效，不允许 get_state(Destroyed)；DESTROYED 仅为逻辑终态标签，不是可查询对象|
|destroy(&handle)|CREATED、READY、STOPPED；FAILED 且失败清理已安全完成|释放 Core 拥有的资源后成功，设置调用者 `handle=NULL`|NULL 参数返回 INVALID_ARGUMENT；INITIALIZING/STARTING/QUIESCING 或仍有资源引用返回 BUSY；RUNNING 返回 INVALID_STATE；所有拒绝均不释放实例且句柄保留|Core 仅释放通过匹配 Allocator 取得的块；调用方存储、Allocator 表/context 不释放|READY 可直接销毁；FAILED 只有清理完成才允许（否则 BUSY）；`*handle==NULL` 返回 OK；对已释放裸指针二次调用属调用方错误|

`DESTROYED` 是成功销毁前的逻辑动作记录，函数返回后对象存储已释放，任何原始别名均悬空。API 不承诺识别悬空指针或让裸指针重复 destroy 安全。若初始化失败回收不可证明已静默，则保留 FAILED 句柄并拒绝释放；首批不应产生此情形，因为不暴露异步操作且 allocator release 为同步、无失败的回收原语。

## 3. 最小 C ABI 草案（待批准）

以下声明展示契约边界，不是冻结头文件。建议放入单一头文件 `include/uim/core.h`。状态/错误采用固定宽度整数 typedef 和宏常量，不依赖 C enum 的实现大小；沿用历史 CONTRACT-001 将 `uim_status_t` 定义为 `int32_t`，状态值采用 `uint32_t`；不使用打包结构，不把 arena 布局暴露到 ABI。

```c
#ifndef UIM_CORE_H
#define UIM_CORE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct uim_core uim_core_t; /* opaque */
typedef int32_t uim_status_t;
typedef uint32_t uim_core_state_t;
#define UIM_ABI_VERSION_1 UINT32_C(0x00010000)
#define UIM_OK INT32_C(0)
#define UIM_ERR_INVALID_ARGUMENT INT32_C(1)
#define UIM_ERR_ABI_MISMATCH INT32_C(2)
#define UIM_ERR_OUT_OF_MEMORY INT32_C(3)
#define UIM_ERR_BUDGET_EXCEEDED INT32_C(4)
#define UIM_ERR_INVALID_STATE INT32_C(5)
#define UIM_ERR_BUSY INT32_C(6)
#define UIM_ERR_INTERNAL INT32_C(7)
#define UIM_ERR_OUTPUT_NOT_EMPTY INT32_C(8)
#define UIM_STATE_CREATED UINT32_C(0)
#define UIM_STATE_INITIALIZING UINT32_C(1)
#define UIM_STATE_READY UINT32_C(2)
#define UIM_STATE_STARTING UINT32_C(3)
#define UIM_STATE_RUNNING UINT32_C(4)
#define UIM_STATE_QUIESCING UINT32_C(5)
#define UIM_STATE_STOPPED UINT32_C(6)
#define UIM_STATE_FAILED UINT32_C(7)

typedef void *(*uim_alloc_fn)(void *context, size_t size, size_t alignment);
typedef void (*uim_free_fn)(void *context, void *ptr, size_t size, size_t alignment);
typedef struct uim_allocator_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  void *context; /* borrowed until destroy returns */
  uim_alloc_fn allocate;
  uim_free_fn deallocate;
  uint64_t instance_budget_bytes;
  uint64_t reserved[2];
} uim_allocator_v1_t;

typedef struct uim_core_config_v1 {
  uint32_t struct_size;
  uint32_t abi_version;
  uint64_t flags; /* must be zero in v1 */
  uint64_t reserved[2];
} uim_core_config_v1_t;

uint32_t uim_core_abi_version(void);
uim_status_t uim_core_create(const uim_core_config_v1_t *config,
                             const uim_allocator_v1_t *allocator,
                             uim_core_t **out_core);
uim_status_t uim_core_init(uim_core_t *core);
uim_status_t uim_core_start(uim_core_t *core);
uim_status_t uim_core_request_stop(uim_core_t *core);
uim_status_t uim_core_get_state(const uim_core_t *core,
                                uim_core_state_t *out_state);
uim_status_t uim_core_destroy(uim_core_t **inout_core);
#ifdef __cplusplus
}
#endif
#endif
```

### ABI 与内存规则

- `uim_status_t` 是与历史 CONTRACT-001 一致的 `int32_t`；状态值和版本/尺寸字段采用固定宽度 `uint32_t/uint64_t`；Allocator 函数的 `size_t`、指针和函数指针采用目标平台自然 C ABI，故 v1 是同一目标 ABI 的源码/二进制接口，不承诺跨架构/编译器二进制互换。错误映射固定如下：NULL 参数/结构无效为 `INVALID_ARGUMENT`；版本或已知版本尺寸不符为 `ABI_MISMATCH`；非空 create 输出槽为 `OUTPUT_NOT_EMPTY`；预算拒绝为 `BUDGET_EXCEEDED`；allocator 返回 NULL 为 `OUT_OF_MEMORY`；不允许的生命周期状态为 `INVALID_STATE`；瞬态未静默/仍有引用销毁为 `BUSY`；内部不变量破坏为 `INTERNAL`。`uim_core_abi_version()` 和每结构 `abi_version + struct_size` 拒绝不兼容输入；v1 只接受准确已知版本/尺寸，未来兼容扩展采用新版本或明确定义的尾部扩展规则。
- 不使用 `#pragma pack`；公开结构按实现自然对齐，消费者须使用同一 ABI 编译器约定；保留字段写零。尺寸/偏移/对齐断言以每个实际构建目标的 C11 编译器布局为基准，C++17 探针在同一 target 对照 C 导出的布局值；证据记录 target triple、系统/处理器、编译器 ID/版本、指针宽度及实际 sizeof/alignof/offsetof。不得把某一平台数值宣称为跨平台常量；每个支持的 CI target 都须分别通过该目标的布局一致性检查。
- C++ 以 `extern "C"` 包裹；默认目标 C 调用约定。若目标平台要求显式调用约定宏，须在冻结前逐平台定义。头文件可由 C11 和 C++17 编译。
- Allocator 函数表及 context 由调用方拥有，至少活到 destroy 返回；Core 不释放它们。分配/释放必须通过同一函数表/context 成对执行；`deallocate` 收到与对应 `allocate` 完全相同的 size/alignment，同步完成且不失败；budget 仅按当前仍存活的 Core 分配计费，释放后恢复可用额度。arena 可实现该表，但其布局不进入公共 ABI。
- `instance_budget_bytes` 是每实例 Core 自有分配总预算，涵盖控制块和所有内部申请；账本按实际请求字节计数，检查加法溢出及 `current + requested <= budget` 后再分配。allocator 收到 Core 请求的非零 size 和对象 `_Alignof(T)` 对齐值；此值须为 C 实现支持的有效对象对齐，allocator 必须返回满足该对齐的存储。Core 只发出实际结构所需对齐，不假定所有对齐均为二次幂。外部 context/arena 元数据由调用方管理，但 backing storage 限制由 allocator 实施。预算不足返回 `UIM_ERR_BUDGET_EXCEEDED`，分配失败返回 `UIM_ERR_OUT_OF_MEMORY`。
- create 要求 `out_core` 指向有效、可读写且已初始化为 NULL 的槽；Core 不清空槽。非空槽返回 `OUTPUT_NOT_EMPTY` 且原值/活动句柄不变；空槽上的后续 create 错误保持 NULL。create 只预检并记账控制块，不预留 init 资源预算；预算足以创建但不足 init 资源时，create 成功返回 CREATED，init 返回 BUDGET_EXCEEDED 并逆序回收已取资源，保留清理完成的 FAILED 句柄。所有配置标量由 Core 复制；回调表按值复制，context 借用；不得保留指向配置栈对象的指针。
- init 仅可取得 CORE-001 实际运行所必需的资源；本契约不强制 init 必须进行动态分配，也不要求创建独立于控制块的空运行上下文。若实现确有运行资源需求，该资源必须由后续状态/运行路径实际持有和使用，且是唯一计划中的 init 分配点；故障注入仅覆盖该真实申请。若最小生命周期实现不需要 init 分配，则 C2 init 分配失败子场景为 N/A，并记录理由；不得为触发测试增加无用途分配。
- 首批无异步操作，因此销毁时无 late callback；destroy 遇到不静默的引用须 BUSY，不释放仍被使用的存储。Allocator 不支持通过 Core API 重入同实例。

本节错误值、结构和函数签名已批准用于 CORE-001 单批；该批准不构成其他 UIM 模块或全项目 ABI 的永久冻结。实现必须遵守当前候选版本；超出该范围的重大契约变更另行决策。

## 4. CORE-002 留待后续

固定容量对象池、容量 N/N+1、释放复用、总预算统计及 SIZE_MAX/对齐边界属于 CORE-002。CORE-001 仅使用可注入的最小有界 Allocator 及失败测试分配器，不实现对象池；它必须通过任务依赖明示引用 MVP-REQ-006 中“每实例总预算/溢出/配对释放”的直接部分，不能暗中把 CORE-002 作为先决。池容量由 CORE-002 具体任务/profile 定义。
