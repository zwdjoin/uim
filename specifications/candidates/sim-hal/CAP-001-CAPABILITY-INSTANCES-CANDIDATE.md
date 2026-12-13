# CAP-001 Capability 实例管理候选契约

**状态：候选，待维护者批准；不授权产品实现。** 基线 UIM main `b618a5e041a2879d1759baa4e3656e6567da64fa`。

## 权威来源与范围

`engineering/tasks/M1/UIM-ENG-CAP-001.yaml` 依赖 CORE-008、GATE-M0，引用 MVP-REQ-008 / TC-CAND-008。当前候选需求标题是“多个能力实例”，TC-CAND-008 仍 `NOT_RUN`、`executable=false`、`expected=null`，来源仅 `UIM-TEST-001 §7 candidate index`。原始规范未恢复。

候选只支持单 Core 多个 Capability instance 的身份、初始绑定、查询和资源生命周期。明确不含 CAP-007 动态运行期增加/移除、不含 CAP-002 auto discovery、CAP-004 Manifest、Desired/Reported、网络或 Sensor 链。

## 接口与行为候选

新增 additive C ABI `uim/core_capability.h`。在 Core READY/Runtime start 前建立固定数量的 Capability instance bindings；start 后只能查询，增删留给后续任务。每实例由 Core-local opaque 128-bit ID 唯一标识，即使相同 kind 也互不混淆。建议仅保证 ID 在创建该 Core object 的生命周期内有效；不承诺跨进程或设备重启稳定。

每份 capability descriptor 按值复制，关联 capability kind、operation kind 与稳定 Provider logical ID。绑定时验证 Provider 已注册且允许对应 operation；查询只读。Provider logical ID 被 replacement 后维持不变，现有 capability binding 不失效；Provider unregister 若仍有 capability refs，返回 BUSY。实际工作仍通过已有 Core Operation / Provider request/response ABI，不允许 Host 触碰私有 manager。

## 精确最大写集

新增：`include/uim/core_capability.h`, `core/capability/capability_registry.c`, `core/capability/capability_registry_internal.h`, `tests/core/test_capability_registry.c`, `tests/core/test_capability_abi.c`。

修改：`core/runtime/core_runtime.c`, `core/runtime/core_runtime_internal.h`, `core/runtime/provider_registry_internal.h`, `core/CMakeLists.txt`, `tests/core/CMakeLists.txt`。

这是局部候选写集；正式任务的 `core/capability/**` 不扩展或修改。公共头、Runtime integration 与测试路径均须维护者单独批准。

## 资源约束与可执行验收

Capability capacity、descriptor bytes 与索引均固定并计入 Core budget。创建/绑定初始集须事务化；部分失败完整回滚。Core close/destroy 在仍有实例、Operation、Runtime 或引用时 BUSY，不释放对象。测试覆盖：同 Core 多个相同 kind IDs 不同；Provider bindings 查询准确；跨 Core/旧 ID 拒绝；capacity/budget failure 不部分创建；运行期新增/删除拒绝；被 Capability 引用的 Provider unregister BUSY；Provider replace 后 logical binding 保留；strict C11/C++ ABI layout 与现有 ABI 回归、Debug/ASan-LSan/UBSan。

## 正式依赖与待决事项

正式依赖沿用 CORE-008、GATE-M0，不新增 DAG 边。该候选不实现自动发现与完整 Capability Framework。维护者批准前须根据恢复原始规范最终决定 ID 的稳定范围、kind/descriptor 元数据和配置生命周期。建议 v1 只保证 Core instance lifetime，pre-start 初始配置，运行期动态增删交由 CAP-007。

## 独立技术评审

2026-12-13 只读评审确认 CAP-001 权威目标仅是多个 Capability instances；动态 add/remove 属于其他候选任务，不应混入；TC-CAND-008 无可执行断言。评审指出 ID 持久性、初始化时机及公共 ABI 尚未由原规范定义，建议先按 Core-local ID 和 pre-start configuration 收敛。未改文件、未运行测试；未形成实现评审结论。
