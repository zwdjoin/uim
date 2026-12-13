# CORE-008 / CAP-001 补充实施契约候选

**状态：候选，待维护者批准；不授权产品代码或测试实施。** 本文补充 PR #52 已合并候选，并绑定维护者 2026-12-13 新确认的两项架构方向。CORE-008/CAP-001 原始规范尚未恢复，MVP-REQ-014/008 仍为 proposed，TC-CAND-014/008 不可执行；正式需求、DAG、GATE-M0 和 M0/M1 验收不变。

## CORE-008 Provider Registry

### 产品目标、依赖与 ABI 候选

为一个 Core Runtime 提供可查询、有界的 logical Provider ID 注册表。正式依赖仍为 CORE-001、CORE-003、GATE-M0；技术复用 Core Runtime、Operation、Handle 和 allocator，不新增正式 DAG 边。

新增独立版本化 uim/core_provider_registry.h；不改变 core.h、core_runtime.h、现有 v1 布局、函数签名或符号。候选 API 为：

- uim_core_runtime_provider_registry_configure(runtime, fixed_capacity)
- uim_core_runtime_provider_register(runtime, descriptor)
- uim_core_runtime_provider_query(runtime, logical_id, out_view)
- uim_core_runtime_provider_replace(runtime, logical_id, descriptor)
- uim_core_runtime_provider_unregister(runtime, logical_id)
- uim_core_runtime_provider_registry_close(runtime)

新增结构包含 struct_size、abi_version 和 reserved-zero 字段。Descriptor 按值复制，包含非零稳定 logical_provider_id 与有界的 operation-kind 集合；不保存 endpoint 地址、函数指针、C++ 对象或外部 buffer。容量是独立显式固定值，不从 operation_capacity 派生；容量、索引和 descriptor 存储由 Core allocator 支付，并以 checked arithmetic 计算。

Registry 只能在 Runtime open 且 Core start 前配置。每次 Operation submit 和 periodic source start 必须检查 Provider ID 已注册且允许该 kind；未知 ID/kind 失败时不创建部分 Operation、Timer 或 Event。logical ID 是稳定逻辑路由键，不是 provider incarnation。

### Replace、错误及资源语义

Replace 仅当该 logical ID 下所有 Operation 已终态且 completion 已消费、无 Provider request/cancel 项、无 UNKNOWN 或未静默资源时允许。活动、取消中、UNKNOWN、终态但 completion 未消费时，replace/unregister 均返回 BUSY；旧 descriptor、结果、状态和输出不变。成功替换只按值替换 descriptor/kind 集合，logical ID 与 Capability 引用保持不变。Unregister 存在 Capability 引用或 Operation/request/completion 项时 BUSY。

按每 Core 外部串行调用，不承诺并发安全。错误应区分 invalid/ABI、not-found、duplicate、busy、capacity/full、budget、exhausted、internal。失败输出遵循统一约定，建议不变；无效 descriptor、容量或 budget 耗尽不留半注册数据。Runtime close/Core destroy 在 Registry 未关闭、仍有引用或 UNKNOWN Operation 时 BUSY 并保留对象。

### Core Registry 与 Host 实际路由一致性

Core Registry 表示该 Core 接受哪些 logical ID/kind，不代表 Host endpoint 存在。Host 实际路由表使用相同 logical_provider_id 为 key；收到 Core request 时必须按 ID 精确查找并核对 operation kind，缺失或不匹配不得 fallback 到默认 Provider。

首次绑定采用串行事务：先在预分配 Host route slot 准备 endpoint，再注册 Core descriptor，最后以无失败的 slot activation 提交路由；Core 注册失败回滚未激活槽。Replace 需先暂停该 ID 的新工作，并确认无旧 Operation/completion/UNKNOWN；预备新 route 与 descriptor 后调用 Core replace，成功后在同一外部串行区内以不分配内存的索引/指针交换提交 Host route，再恢复生产。Core replace 失败则旧 Host route 不变。该次序避免 Core 与 Host 已提交映射不一致的可观察窗口。Endpoint 生命周期长于该路由下的所有请求。

当前 Runtime Host 仅持有单个 VirtualTemperatureProvider 引用，不能视为通用 Registry 路由。为兑现跨层一致性，CORE-008 候选最大写集还需增加：

- 新增 platforms/simulation/provider_endpoint.hpp
- 新增 platforms/simulation/provider_route_table.hpp
- 新增 platforms/simulation/provider_route_table.cpp
- 新增 tests/platforms/test_simulation_provider_routes.cpp
- 修改 platforms/simulation/runtime_host.hpp
- 修改 platforms/simulation/runtime_host.cpp
- 修改 platforms/simulation/CMakeLists.txt
- 修改 tests/platforms/CMakeLists.txt

路由表为 Host/Session 配置的固定容量；关闭先停止生产、排空 request、completion 和静默确认，之后才清空 endpoint。Route 满、预算失败或 ID/kind 不匹配时替换保留旧 route。

### CORE-008 精确候选最大写集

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
- 加上本节列出的 8 条 Simulator 路径

以上为一个 CORE-008 产品 PR 的最大写集建议，不修改正式任务 YAML 宽泛写权限。

### CORE-008 可执行验收

1. 固定容量配置、register/query/replace/unregister、同 Core ID 唯一及跨 Core 隔离。
2. 未注册 ID/不支持 kind 的 direct submit 和 periodic source start 拒绝且无资源部分创建。
3. 活动、取消中、UNKNOWN、completion 未消费时 replace/unregister 返回 BUSY，旧 Core descriptor/Host route/输出不变；排空并消费后替换成功且 logical ID 不变。
4. 旧 endpoint 迟到/重复响应按现有 Operation ID 状态规则拒绝；新工作只到新 endpoint。
5. Registry/route full、Core budget、descriptor 无效、Core replace 失败均原子回滚。
6. 缺 route 或 ID/kind 不匹配无 fallback，错误可观察且 Operation 保留策略符合 Provider failure/UNKNOWN 安全语义。
7. UNKNOWN 时换路持续 BUSY；无静默确认时不释放 request/endpoint。
8. Runtime close/Core destroy 在 Registry 未关闭、Capability 引用或 UNKNOWN 存在时 BUSY。
9. Strict C11、C/C++ ABI layout、既有 core.h/core_runtime.h 兼容，Debug/ASan/LSan/UBSan Core 与 Host 回归。

独立设计评审检查点：completion 必须关联 Provider ID；direct submit 和 periodic source 两个入口都校验；Host commit 不得有失败分配步骤；静默确认须证明底层不再访问旧 endpoint/request；外部串行化必须明示。仍待决定：kind 集合最大项数/布局、STOPPED 后 query/unregister 规则，以及新增 Host route 路径是否纳入最终精确实施授权。

## CAP-001 Capability 实例

### 目标、依赖与 ABI 候选

在单 Core Runtime 内创建、查询多个 Capability 实例，并在停止后显式释放。正式依赖仍为 CORE-008、GATE-M0；复用 Core allocator、Runtime lifecycle、Handle 和稳定 Provider ID，不增 DAG 边。排除自动发现、Manifest、网络、Sensor、跨设备持久 ID、运行期动态 add/remove。

新增 additive include/uim/core_capability.h，不改现有公开 ABI。候选 API：

- uim_capability_id_v1_t { uint64_t opaque[2]; }
- uim_core_capability_capacity_configure(runtime, capacity, descriptor_bytes)
- uim_core_capability_create(runtime, descriptor, out_id)
- uim_core_capability_query(runtime, id, out_view)
- uim_core_capability_release(runtime, id)

配置、descriptor、view 均带 size/version/reserved 字段。Descriptor 按值复制 capability_kind、稳定 logical provider_id、operation-kind 集合及限长参数字节。不持有用户指针、回调、C++ 对象或外部 buffer。Capacity 和 descriptor bytes 固定并计入 Core allocator budget，创建事务化。

ID 为非零 Core-local opaque 128-bit value，在该 Runtime 生命周期中唯一；建议使用 Core-local 单调 ID 序号、release 后不复用，耗尽明确返回 EXHAUSTED。相同 kind 可有多个不同 ID；不承诺 Core/runtime 销毁后的重启或跨进程稳定性。

Capacity 配置和实例创建只允许 Core READY/start 前；start 后 create/reconfigure 返回 INVALID_STATE，运行期 query 只读。Stop/quiesce 且 Operation completion 已消费、无 UNKNOWN/静默资源后，调用方必须逐个显式 release。存在任一 live 实例时 Runtime close/Core destroy 返回 BUSY 并保留对象；foreign/zero/released ID 返回确定错误且不改状态。Capability 引用的 Provider 不可 unregister；replace 不改变 Provider logical ID 与 binding。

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

局部最大写集不扩展正式任务 YAML 的 core/capability/** 全局写权限。

### CAP-001 可执行验收

1. 多个相同 kind 实例产生不同非零 ID，查询返回按值且精确的 descriptor/Provider/kind。
2. start 前配置/创建成功；start 后创建/重配拒绝；运行期 query 不改状态。
3. 同 Core ID 唯一、跨 Core 隔离；zero/foreign/stale/released ID 拒绝；release 后不复用。
4. Stop 后未释放实例使 close/destroy BUSY；所有实例显式释放且其他资源排空后可关闭。
5. UNKNOWN 或未消费 completion 时 release/close 保留资源；静默确认/消费后再允许释放。
6. Provider 未注册/kind 不支持时 binding 失败；有 Capability 引用时 unregister BUSY；Provider replace 后 binding logical ID 不变。
7. capacity/descriptor-byte/budget 耗尽及构建中失败事务回滚，ID 输出按约定不变。
8. Strict C11、C/C++ ABI layout、既有公开 ABI 兼容，Debug/ASan/LSan/UBSan Core 回归。

独立设计评审检查点：128-bit ID 只在一个 Core Runtime 生命周期内唯一；allocation 与 capacity accounting 不引入全局设备状态；create/rollback/release 的 Provider 引用计数一致；停止、quiesce、completion drain、release 的状态顺序清楚；descriptor 仅存按值有限数据。待维护者最终决定 descriptor 最大字节数/kind 集合与 Core STOPPED 状态的权威定义。

## 授权边界

本文只补足 PR #52 对 CORE-008/CAP-001 的方向批准，不授权这两项产品代码或产品测试。两项仍需维护者批准具体契约正文、精确路径、公共 ABI layout 和验收。本文不改变已批准的 Demo/Session、Host 生命周期、规模验证三个切片。
