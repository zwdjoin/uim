# CORE-008 Provider Registry 候选契约

**状态：候选，待维护者批准；不授权产品实现。** 基线 UIM main `b618a5e041a2879d1759baa4e3656e6567da64fa`。

## 权威来源与范围

`engineering/tasks/M1/UIM-ENG-CORE-008.yaml` 当前依赖 CORE-001、CORE-003、GATE-M0，引用 MVP-REQ-014 / TC-CAND-014。注册表中 MVP-REQ-014 标题为“Provider 替换”，TC-CAND-014 `NOT_RUN`、`executable=false`、`expected=null`，来源仅 `UIM-TEST-001 §7 candidate index`。原始规范尚未恢复，以下是窄化候选，不是冻结行为。

目标为 Core Runtime 内 bounded Provider Registry 的注册、查询、替换与生命周期；不实现自动发现、Manifest、Capability Framework、网络或 Sensor。

## 接口与行为候选

新增独立、版本化 `core_provider_registry.h` C ABI。每个 Core 以稳定 logical `provider_id` 标识 Provider；Core 按值复制 descriptor/operation-kind 元数据，不持有 C++ 对象、function pointer 或外部 buffer。Host 仍通过既有显式 Provider request/response ABI 处理 endpoint。

建议 v1 保持串行 replacement：若该 `provider_id` 有 Accepted/Running/Cancel-requested/UNKNOWN Operation，replace 与 unregister 均返回 BUSY，输出和状态不变；已有 Operation 完成/静默、completion 被消费后，才可原子切换 descriptor/endpoint；同 logical ID 的 Capability references 继续有效，后续工作到新 endpoint。Existing operation ID/stale-generation 保护迟到和重复响应。注册、查询、替换与解绑操作全有界；满容量、budget exhaustion 或无效 descriptor 失败时完整回滚。兼容建议：不改 `core.h`, `core_runtime.h` 或 `uim_provider_request_v1_t` 布局；若需求必须允许跨代在途 Operations，则另作 v2 ABI 设计，不把 generation 塞入现有 v1。

## 精确最大写集

新增：`include/uim/core_provider_registry.h`, `core/runtime/provider_registry.c`, `core/runtime/provider_registry_internal.h`, `tests/core/test_provider_registry.c`, `tests/core/test_provider_registry_abi.c`。

修改：`core/runtime/core_runtime.c`, `core/runtime/core_runtime_internal.h`, `core/runtime/operation.c`, `core/runtime/operation_internal.h`, `core/CMakeLists.txt`, `tests/core/CMakeLists.txt`。

该路径集合是局部候选写集；不修改全局任务 YAML 的宽泛写权限。新增公共 ABI 和测试路径需单独被维护者批准。

## 资源、生命周期与可执行验收

固定注册容量和 descriptor bytes 由 Core allocator/budget 支付；实例/描述符不持有外部指针。Runtime close/Core destroy 在 Registry 未关闭或仍有引用时 BUSY 并保留对象。测试覆盖：注册/query；同一 Core 唯一 ID 与跨 Core 隔离；在途及 UNKNOWN Operation 时 replace/unregister BUSY 且状态不变；完成及 drain 后原子替换；旧/foreign/stale handle 拒绝；容量/预算失败全回滚；Strict C11、C/C++ layout probe、既有 `core.h` / `core_runtime.h` ABI compatibility、Core Debug/ASan-LSan/UBSan 回归。

## 正式依赖与待决事项

正式依赖沿用 CORE-001、CORE-003、GATE-M0，不加 DAG 边；技术上复用现有 Core Runtime、Operation、Handle 和 allocator。维护者需在批准前确认：

1. replacement 是否必须等所有旧 Operation 排空（推荐），或需支持多 generation 并发（需要新的 versioned API）。
2. Registry capacity 由 `operation_capacity` 派生，还是另加 additive runtime config/open API。
3. Provider id 是稳定 logical route key，还是公开的可变 incarnation；现有 v1 的 request 仅传 logical provider ID。

现有 HAL-002 显式 endpoint 可继续工作，不要求该 Registry 成为 HAL-002 新增正式依赖。

## 独立技术评审

2026-12-13 只读评审确认 CORE-008 的 formal dependencies 以及需求/TC 仅候选且不可执行；无来源支持自动发现等扩展。评审推荐在活动或 UNKNOWN Operation 时拒绝替换，并明确公共 ID 与 generation 行为。未改文件、未运行测试；未形成实现评审结论。
