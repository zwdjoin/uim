# Simulation Host 生命周期安全与设备故障隔离候选契约

**状态：候选，待维护者批准；不授权产品实现。** 基线 UIM main `b618a5e041a2879d1759baa4e3656e6567da64fa`。

## 目标与来源

让一个设备 Host 的可恢复错误隔离于其它设备，同时保留异常实例的 Core-owned 未决资源。当前 `SimulationRuntimeHost` destructor 在 Core 仍存在且 `close()!=Ok` 时 `std::terminate()`；它防止静默丢弃 UNKNOWN 操作，但会把单设备故障升级为整个进程中止。当前 DES dispatcher 收到一个 Host 的失败会返回 `DispatchFailed`，停止整个 DES。维护者要求保留 UNKNOWN 资源和 Provider 静默确认语义。

## 候选行为契约

- Host destructor 的安全保护继续生效；不得删除、绕过或改成“忽略 BUSY 后释放”。
- Session dispatcher 对经识别的 Host-local 错误记录设备状态、停止该实例后续 wake，并保留完整 Host/Provider/Core 上下文；返回成功让其它 Host 的 DES 事件继续处理。全局 DES/HAL 内部一致性错误仍停止 Session。
- 提供最小 `retry_host(owner_key)`，在同一 Host/Operation 上显式重试恢复；不创建替代 Core、不复用旧 ID。
- UNKNOWN 只有在匹配的真实 Provider response/cancel silence confirmation 证明不再访问请求/资源后才可排空。取消请求本身不是静默证明。
- Session `close()` 尝试正常实例关闭；任一 Core BUSY 时返回 BUSY/不完整并保留整个 Session 及未解决 Host。调用方须保持 Session 存活直到显式恢复或终止其生命周期。
- 纯虚拟 Provider 是同步场景规划器，但 Host 当前持有 pending response；契约须明确定义虚拟 Provider 停止何时证明没有未来响应，不从“没有 worker”推导为可强制释放。

## 精确最大写集

新增：`tests/platforms/test_simulation_runtime_lifecycle.cpp`。

修改：`platforms/simulation/runtime_host.hpp`, `platforms/simulation/runtime_host.cpp`, `platforms/simulation/runtime_session.hpp`, `platforms/simulation/runtime_session.cpp`, `platforms/simulation/virtual_temperature_provider.hpp`, `platforms/simulation/virtual_temperature_provider.cpp`, `platforms/simulation/CMakeLists.txt`, `tests/platforms/CMakeLists.txt`。

## 资源与兼容性

隔离 Host 的 Core allocator、request/result buffers、Operation、Provider mapping、HAL wake owner slot 均保留。不得释放 UNKNOWN 资源、伪造 success/cancel、无限自动重建或新建通用故障管理框架。仅改 C++ Simulation 层，不改公共 Core C ABI。

## 可执行验收

1. 单设备 Provider failure 时 Session 记下失败并继续让其它设备完成采样。
2. 单设备 UNKNOWN 时其它设备继续；异常 Host 仍可查询，Session close 返回 BUSY，Core/Operation/request 等资源保持占用。
3. 迟到真实响应或静默确认后，对原实例显式 `retry_host`，完成 drain/close/destroy。
4. 无静默确认时每次关闭都保持 BUSY，不得析构释放。
5. 全局 DES/HAL 内部错误停止 Session，区别于设备级故障。
6. Debug/ASan/LSan/UBSan 验证无泄漏、use-after-free 或双重释放。

## 依赖与未决事项

依赖 Simulation Session/Demo 切片和现有 Host。形式 DAG 不变。维护者需决定 UNKNOWN 长期未解决时 Demo 进程是否必须保持运行；推荐明确返回 BUSY 并由调用方继续持有 Session。禁止用 `_Exit`、故意泄漏或忽略 destructor guard 构造表面“正常退出”。

## 独立技术评审

2026-12-13 只读评审确认 Host destructor guard 是必要安全保护、但当前单 Host 错误会停止 DES；共享 DES 的 domain/epoch 一致性当前只是调用方前置条件。评审建议设备级隔离加保留/显式恢复，并指出全局关闭在 UNKNOWN 时仍必须 BUSY。未改文件、未运行测试；该意见不是实现评审。
