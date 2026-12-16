# CORE-008 / CAP-001 补充实施契约候选

**状态：经维护者批准的实施契约候选；产品实施授权已授予。** 本文补充 PR #52 已合并候选，并绑定维护者在 PR #53 Head `3ffe96256e4d2e96ce949520904813345afa03d1` 上的明确决策。CORE-008/CAP-001 原始规范尚未恢复，MVP-REQ-014/008 仍为 proposed，TC-CAND-014/008 不可执行；正式需求、DAG、GATE-M0 和 M0/M1 验收不变。ABI 为本批次开发候选，集成完成前不作为正式发布或冻结 ABI。

## CORE-008 Provider Registry

### 产品目标、依赖与 ABI 候选

为一个 Core Runtime 提供可查询、有界的 logical Provider ID 注册表。正式依赖仍为 CORE-001、CORE-003、GATE-M0；技术复用 Core Runtime、Operation、Handle 和 allocator，不新增正式 DAG 边。

新增独立版本化 `include/uim/core_provider_registry.h`；不改变 `core.h`、`core_runtime.h`、现有 v1 布局、函数签名或符号。所有结构使用固定宽度整数、自然 C ABI 对齐、禁止打包；调用方须按 `struct_size` 精确匹配、提供 v1 `abi_version`，且所有 reserved/未使用数组项清零。公共结构不得含指针，避免跨语言布局和所有权差异。API 为：

- uim_core_runtime_provider_registry_configure(runtime, config)
- uim_core_runtime_provider_register(runtime, descriptor)
- uim_core_runtime_provider_query(runtime, logical_id, out_view)
- uim_core_runtime_provider_replace(runtime, logical_id, descriptor)
- uim_core_runtime_provider_unregister(runtime, logical_id)
- uim_core_runtime_provider_registry_close(runtime)

函数签名固定为：`uim_status_t uim_core_runtime_provider_registry_configure(uim_core_runtime_t *, const uim_provider_registry_config_v1_t *)`；`register/replace` 接收 `const uim_provider_descriptor_v1_t *`；`query` 接收 `uint64_t logical_provider_id` 和 `uim_provider_view_v1_t *`；`unregister` 接收 `uint64_t logical_provider_id`；`registry_close` 接收 `uim_core_runtime_t *`。所有结构体指针均不得为 NULL。状态码使用 `int32_t` 的 `uim_status_t`；模块新增 `NOT_FOUND=17`、`DUPLICATE=18`，并复用 Core 现有 0–16 状态值，不更改它们。

v1 ABI 布局明确如下（成员按列出顺序，C11/C++17 默认 ABI 对齐）：`uim_provider_registry_config_v1_t` 为 32 B：`uint32_t struct_size, abi_version`、`uint64_t capacity`、`uint64_t reserved[2]`；`uim_provider_descriptor_v1_t` 为 72 B：`uint32_t struct_size, abi_version`、`uint64_t logical_provider_id`、`uint32_t operation_kind_count, flags`、`uint32_t operation_kinds[8]`、`uint64_t reserved[2]`。`uim_provider_view_v1_t` 使用相同 72 B 布局。Provider kind 仍用既有 ABI 的 `uint32_t`，非零且 descriptor 内不得重复；最大集合为 8 项，count 为 1–8，未使用 kind 项和 reserved 必须为零。descriptor 按值复制，包含非零稳定 logical_provider_id；不保存 endpoint 地址、函数指针、C++ 对象或外部 buffer。容量是独立显式固定值，不从 operation_capacity 派生；容量、索引和 descriptor 存储由 Core allocator 支付，并以 checked arithmetic 计算。运行时容量或 Core budget 不足时返回既有 BUSY/BUDGET_EXCEEDED/OUT_OF_MEMORY/EXHAUSTED 状态，并回滚，不留下半配置状态。

Registry 只能在 Runtime open 且 Core start 前配置。每次 Operation submit 和 periodic source start 必须检查 Provider ID 已注册且允许该 kind；未知 ID/kind 失败时不创建部分 Operation、Timer 或 Event。logical ID 是稳定逻辑路由键，不是 provider incarnation。

### Replace、错误及资源语义

Replace 仅当该 logical ID 下所有 Operation 已终态且 completion 已消费、无 Provider request/cancel 项、无 UNKNOWN 或未静默资源时允许；且新 descriptor 必须继续包含所有当前绑定 Capability 所要求的 operation kind。删去任何被引用 kind 时返回 BUSY，旧 descriptor、结果、状态及 Host route 均不变。活动、取消中、UNKNOWN、静默未确认或终态但 completion 未消费时，replace/unregister 均返回 BUSY。Unregister 还要求无 Capability 引用、无周期 Source 或排队 Trigger 引用、无活动或未消费 Completion、无 Provider request/cancel 项、无 UNKNOWN 且所有相关底层资源已静默，并保证 Host endpoint 不再被相关请求访问。成功替换只按值替换 descriptor/kind 集合，logical ID 与 Capability 引用保持不变。STOPPED 后查询仍可用且只读；STOPPED 后仍禁止 register/replace。Provider unregister 可在 STOPPED 后作为限定停机清理操作执行，但须继续满足以上全部安全条件；任一条件不满足时返回 BUSY 且 Core、资源、引用及 Host route 状态不变。运行期串行调用，不承诺并发安全。

错误语义：参数/保留字段错误为 `UIM_ERR_INVALID_ARGUMENT`，layout/version 不匹配为 `UIM_ERR_ABI_MISMATCH`，未找到为模块 `NOT_FOUND`，重复 ID 为模块 `DUPLICATE`，有引用或资源未清理为 `UIM_ERR_BUSY`，固定容量耗尽为 `UIM_CORE_RUNTIME_ERR_QUEUE_FULL`，算术/序号耗尽为 `UIM_CORE_RUNTIME_ERR_EXHAUSTED`，预算失败使用 `UIM_ERR_BUDGET_EXCEEDED`，分配失败用 `UIM_ERR_OUT_OF_MEMORY`。输出参数失败时保持原值。Registry close 在 Core STOPPED 且无注册项/引用时允许；Runtime close/Core destroy 在 Registry 未关闭、仍有引用或 UNKNOWN Operation 时 BUSY 并保留对象。

### Core Registry 与 Host 实际路由一致性

Core Registry 表示该 Core 接受哪些 logical ID/kind，不代表 Host endpoint 存在。Host 实际路由表使用相同 logical_provider_id 为 key；收到 Core request 时必须按 ID 精确查找并核对 operation kind，缺失或不匹配不得 fallback 到默认 Provider。

首次绑定采用串行事务：先在预分配 Host route slot 准备 endpoint，再注册 Core descriptor，最后以无失败的 slot activation 提交路由；Core 注册失败回滚未激活槽。Replace 需先暂停该 ID 的新工作，并确认无旧 Operation/completion/UNKNOWN；预备新 route 与 descriptor 后调用 Core replace，成功后在同一外部串行区内以不分配内存的索引/指针交换提交 Host route，再恢复生产。Core replace 失败则旧 Host route 不变。该次序避免 Core 与 Host 已提交映射不一致的可观察窗口。Endpoint 生命周期长于该路由下的所有请求。

当前 Runtime Host 仅持有单个 VirtualTemperatureProvider 引用，不能视为通用 Registry 路由。为兑现跨层一致性，CORE-008 的 19 条最大路径按 Core 11 条、Simulator/测试 8 条精确限定如下（下面只列出后 8 条）：

- 新增 platforms/simulation/provider_endpoint.hpp
- 新增 platforms/simulation/provider_route_table.hpp
- 新增 platforms/simulation/provider_route_table.cpp
- 新增 tests/platforms/test_simulation_provider_routes.cpp
- 修改 platforms/simulation/runtime_host.hpp
- 修改 platforms/simulation/runtime_host.cpp
- 修改 platforms/simulation/CMakeLists.txt
- 修改 tests/platforms/CMakeLists.txt

路由表为 Host/Session 配置的固定容量；关闭先停止生产、排空 request、completion 和静默确认，之后才清空 endpoint。Route 满、预算失败或 ID/kind 不匹配时替换保留旧 route。

### CORE-008 精确候选最大写集：Core 11 条

- 新增 include/uim/core_provider_registry.h
- 新增 core/runtime/provider_registry.c
- 新增 core/runtime/provider_registry_internal.h
- 修改 core/runtime/core_runtime.c
- 修改 core/runtime/core_runtime_internal.h
- 修改 core/runtime/operation.c
- 修改 core/runtime/operation_internal.h
- 修改 core/CMakeLists.txt
- 新增 tests/core/test_provider_registry.c
- 新增 tests/core/test_provider_registry_abi.c
- 修改 tests/core/CMakeLists.txt

Simulator/测试 8 条路径为：

- 新增 platforms/simulation/provider_endpoint.hpp
- 新增 platforms/simulation/provider_route_table.hpp
- 新增 platforms/simulation/provider_route_table.cpp
- 新增 tests/platforms/test_simulation_provider_routes.cpp
- 修改 platforms/simulation/runtime_host.hpp
- 修改 platforms/simulation/runtime_host.cpp
- 修改 platforms/simulation/CMakeLists.txt
- 修改 tests/platforms/CMakeLists.txt

以上合计 19 条路径，为一个 CORE-008 产品 PR 的精确最大写集，不修改正式任务 YAML 宽泛写权限。

### CORE-008 可执行验收

1. 固定容量配置、register/query/replace/unregister、同 Core ID 唯一及跨 Core 隔离。
2. 未注册 ID/不支持 kind 的 direct submit 和 periodic source start 拒绝且无资源部分创建。
3. 活动、取消中、UNKNOWN、completion 未消费时 replace/unregister 返回 BUSY，旧 Core descriptor/Host route/输出不变；排空并消费后替换成功且 logical ID 不变。
4. 旧 endpoint 迟到/重复响应按现有 Operation ID 状态规则拒绝；新工作只到新 endpoint。
5. Registry/route full、Core budget、descriptor 无效、Core replace 失败均原子回滚；8 项 kind 边界、重复 kind、零/超界计数均有测试。
6. 缺 route 或 ID/kind 不匹配无 fallback，错误可观察且 Operation 保留策略符合 Provider failure/UNKNOWN 安全语义。
7. UNKNOWN 时换路持续 BUSY；无静默确认时不释放 request/endpoint。
8. Runtime close/Core destroy 在 Registry 未关闭、Capability 引用或 UNKNOWN 存在时 BUSY。
9. Strict C11、C/C++ ABI layout、既有 core.h/core_runtime.h 兼容，Debug/ASan/LSan/UBSan Core 与 Host 回归。

独立设计评审检查点：completion 必须关联 Provider ID；direct submit 和 periodic source 两个入口都校验；Host commit 不得有失败分配步骤；静默确认须证明底层不再访问旧 endpoint/request；外部串行化必须明示。已按批准决策把 kind 集合固定为 8 项并确定 v1 布局、STOPPED 查询语义、replace 对 Capability kind 的兼容约束。19 条 CORE-008 精确最大产品路径均在“CORE-008 精确候选最大写集”列明，包括 8 条 Simulator Host route 路径。

## CAP-001 Capability 实例

### 目标、依赖与 ABI 候选

在单 Core Runtime 内创建、查询多个 Capability 实例，并在停止后显式释放。正式依赖仍为 CORE-008、GATE-M0；复用 Core allocator、Runtime lifecycle、Handle 和稳定 Provider ID，不增 DAG 边。排除自动发现、Manifest、网络、Sensor、跨设备持久 ID、运行期动态 add/remove。

新增 additive `include/uim/core_capability.h`，不改现有公开 ABI。v1 ABI 布局明确如下：`uim_capability_id_v1_t` 为 16 B，由 `uint64_t instance_domain` 与 `uint64_t sequence` 组成（成员以 `opaque[2]` 表示）；`uim_capability_registry_config_v1_t` 为 40 B：`uint32_t struct_size, abi_version`、`uint64_t capacity, parameter_byte_budget, reserved[2]`；`uim_capability_descriptor_v1_t` 和 `uim_capability_view_v1_t` 均为 208 B：`uint32_t struct_size, abi_version, capability_kind, operation_kind_count`、`uint64_t logical_provider_id`、`uint32_t operation_kinds[8]`、`uint32_t parameter_size, flags`、`uint8_t parameter_bytes[128]`、`uint64_t reserved[2]`。均用自然 ABI 对齐、不打包、reserved 和未使用数组/尾部字节置零。Provider kind 沿用 `uint32_t`；配置时提供最大实例容量及所有实例参数字节总预算，单实例参数长度 0–128 B。

- uim_core_capability_registry_configure(runtime, config)
- uim_core_capability_create(runtime, descriptor, out_id)
- uim_core_capability_query(runtime, id, out_view)
- uim_core_capability_release(runtime, id)

函数签名固定为：`uim_status_t uim_core_capability_registry_configure(uim_core_runtime_t *, const uim_capability_registry_config_v1_t *)`；`create` 接收 `const uim_capability_descriptor_v1_t *` 和 `uim_capability_id_v1_t *`；`query` 接收 `const uim_capability_id_v1_t *` 与 `uim_capability_view_v1_t *`；`release` 接收 `const uim_capability_id_v1_t *`。新增 `UIM_CAPABILITY_ERR_NOT_FOUND=19`，foreign/zero/stale/released ID 统一返回该状态；其它错误复用既有 `uim_status_t` 值，不修改现有 ABI。

配置、descriptor、view 均带 size/version/reserved 字段。Descriptor 按值复制 capability_kind、稳定 logical provider_id、operation-kind 集合及限长参数字节。不持有用户指针、回调、C++ 对象或外部 buffer。Capacity 和 descriptor bytes 固定并计入 Core allocator budget，创建事务化。

ID 的 `opaque[0]` 为 Core Handle registry 在当前进程分配的非零 `instance_domain`，`opaque[1]` 为该 Runtime 单调递增的非零 Capability 序号。domain 复用 Handle registry 已有进程级唯一域分配，不新增全局设备状态；序号 release 后永不复用。查找须同时匹配 domain 与序号，foreign Core ID 即使 local sequence 相同也拒绝。序号溢出返回 `UIM_CORE_RUNTIME_ERR_EXHAUSTED`。相同 kind 可有多个不同 ID；不承诺 Core/runtime 销毁后或跨进程稳定性。

配置和实例创建只允许 Core READY/start 前；start 后 create/reconfigure 返回 `UIM_ERR_INVALID_STATE`。query 在 Runtime 存活期间可用，包括 STOPPED，且始终只读；release 只允许 Core STOPPED 后执行，作为显式 teardown 操作，不可在运行期改变 Capability 集合。配置容量和参数字节总预算分别固定；存储按 `capacity * sizeof(slot)` checked arithmetic 预分配并由 Core allocator 计费，参数预算是累计上限。单个 descriptor 的参数超过 128 B 返回 `UIM_ERR_INVALID_ARGUMENT`；累计参数预算耗尽返回 `UIM_ERR_BUDGET_EXCEEDED`；实例容量耗尽返回 `UIM_CORE_RUNTIME_ERR_QUEUE_FULL`。上述失败均不改变输出或 Provider 引用。Core stop/quiesce 后，调用方须确认所有 Operation completion 已消费且无 UNKNOWN/未静默资源，再逐个 release；若仍有这些资源，release 返回 BUSY，保留 Capability、Provider 引用和底层资源。存在任一 live 实例时 Runtime close/Core destroy 返回 BUSY 并保留对象；foreign/zero/released ID 返回确定错误且不改状态。Capability 引用 Provider 不可 unregister；replace 必须保留每个绑定 Capability 要求的 kind 且不改变 Provider logical ID 与 binding。

### CAP-001 精确候选最大写集

- 新增 include/uim/core_capability.h
- 新增 core/capability/capability_registry.c
- 新增 core/capability/capability_registry_internal.h
- 修改 core/runtime/core_runtime.c
- 修改 core/runtime/core_runtime_internal.h
- 修改 core/runtime/provider_registry_internal.h
- 修改 core/CMakeLists.txt
- 新增 tests/core/test_capability_registry.c
- 新增 tests/core/test_capability_abi.c
- 修改 tests/core/CMakeLists.txt

CAP-001 精确最大写集为上述 10 条路径。局部最大写集不扩展正式任务 YAML 的 core/capability/** 全局写权限。

错误语义复用 `UIM_ERR_INVALID_ARGUMENT`、`UIM_ERR_ABI_MISMATCH`、`UIM_ERR_INVALID_STATE`、`UIM_ERR_BUSY`、`UIM_ERR_BUDGET_EXCEEDED`、`UIM_ERR_OUT_OF_MEMORY` 和 `UIM_CORE_RUNTIME_ERR_EXHAUSTED`；无效/foreign/stale ID 使用同一确定的 `NOT_FOUND` 错误，不泄露其他实例是否存在。所有失败输出保持原值。关闭 Registry 仅在 STOPPED 且所有 Capability 均已 release 后允许。

### CAP-001 可执行验收

1. 多个相同 kind 实例产生不同非零 ID，查询返回按值且精确的 descriptor/Provider/kind。
2. start 前配置/创建成功；start 后创建/重配拒绝；运行期 query 不改状态。
3. 同 Core ID 唯一、跨 Core 隔离；zero/foreign/stale/released ID 拒绝；release 后不复用。
4. STOPPED 后 query 仍成功且不改变状态；未释放实例使 close/destroy BUSY；排空后允许 teardown-only release，所有实例显式释放后可关闭。
5. UNKNOWN 或未消费 completion 时 release/close 保留资源；静默确认/消费后再允许释放。
6. Provider 未注册/kind 不支持时 binding 失败；有 Capability 引用时 unregister BUSY；Provider replace 后 binding logical ID 不变。
7. capacity/descriptor-byte/budget 耗尽及构建中失败事务回滚，ID 输出按约定不变。
8. Strict C11、C/C++ ABI layout、既有公开 ABI 兼容，Debug/ASan/LSan/UBSan Core 回归。

独立设计评审检查点：ID 的 domain 来源可跨 Core 区分且序号不复用；allocation 与 capacity accounting 不引入全局设备状态；create/rollback/release 的 Provider 引用计数一致；停止、quiesce、completion drain、release 的状态顺序清楚；descriptor 仅存按值有限数据。已按批准决策固定 8 项 kind、每实例 128 B 参数上限及 16 B ID/v1 结构布局。CAP-001 精确最大写集为本节列出的 10 条路径。

## 授权边界

CORE-008 的 19 条路径和 CAP-001 的 10 条路径分别为各自独立产品 PR 的精确最大写集；两个切片依次实施，CAP-001 仅在 CORE-008 集成后开始。产品代码及专项/回归测试已获本阶段明确授权。本文不改变正式 GATE-M0、DAG、REQ/TC 或 M0/M1 结论，也不改变已交付的 Demo/Session、Host 生命周期、规模验证切片。
