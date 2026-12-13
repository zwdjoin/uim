# 独立产品 Demo 与 Simulation Session 候选契约

**状态：候选，待维护者批准；不授权产品实现。** 基线 UIM main `b618a5e041a2879d1759baa4e3656e6567da64fa`。

## 目标与来源

提供独立于 CTest harness 的温度采样 CLI，运行真实 C11 Core/Runtime Host、真实 C++17 Simulator DES、HAL-001 与虚拟温度 Provider。来源为已合并 PR #49–#51 与维护者确认的仿真优先、真实 Core 运行于 Simulator 的产品方向。既有两 Host 测试不是独立 Demo，也不证明规模目标。

## 接口与行为

新增组合接口 `SimulationRuntimeSession::open(config)`, `run_until(end_ns)`, `request_stop()`, `stats()`, `close()`。Session 拥有唯一 `DesLoop`、相应 HAL adapter、有限 Host/Provider 集合；所有 Host 从 Session 配置继承同一 `time_domain_id` / `epoch_id`，每设备有唯一 `owner_key`、Core、Runtime、allocator budget 与 Provider endpoint。CLI 参数：`--devices`, `--duration-ns`, `--period-ns`, `--initial-millic`, `--step-millic`；初始实现上限 100 台，所有输入、时间加法和容量算术必须检查。CLI 直接运行并输出稳定顺序的 JSON Lines，包含设备样本、请求/响应/Operation 完成和最终资源统计。墙钟耗时只用于测量，不反馈给虚拟时钟，不参与确定性摘要。

## 精确最大写集

新增：

- `platforms/simulation/runtime_session.hpp`
- `platforms/simulation/runtime_session.cpp`
- `simulator/apps/temperature_sampling_demo.cpp`
- `simulator/apps/CMakeLists.txt`
- `tests/platforms/test_simulation_runtime_session.cpp`

修改：

- `platforms/simulation/runtime_host.hpp`
- `platforms/simulation/runtime_host.cpp`
- `platforms/simulation/CMakeLists.txt`
- `tests/platforms/CMakeLists.txt`
- 根 `CMakeLists.txt`

## 资源、所有权与兼容性

所有 Core/Runtime/Timer/Operation/Event/Completion/Provider/sample/DES/HAL 容量有限，checked arithmetic 后分配；无隐藏线程、无界队列、Mock Core 或私有 Core 头文件。销毁顺序是 Hosts → Providers → HAL → DES。既有 C ABI 不变；Session 只增加 Simulator C++ 接口。未决 Operation 不能因 Session close/destructor 被提前释放。

## 可执行验收

1. 独立从 shell 构建并运行 CLI，不把 CTest 当唯一入口。
2. 单设备真实周期温度请求、响应、Operation 完成和多样本重 arm 有序输出。
3. 覆盖设备数/周期/时长/温度输入解析与边界错误；失败时返回非零退出码。
4. 共享 DES 的所有 Host 使用同一 domain/epoch，不同设备请求、owner、结果和 wake 相互隔离。
5. 正常 stop → drain → close → destroy 成功；另有 CTest smoke 验证常规调用。
6. strict C11/C++17、现有 Core/DES/HAL 回归与适用 Debug/ASan/LSan/UBSan。

## 真实依赖与正式边界

依赖已合并 Core Runtime、Producer、DES、HAL-001、Runtime Host。此实施次序不宣称 HAL-002 正式验收，不修改 GATE-M0 或正式 DAG。规模验收另由独立规模切片定义。

## 独立技术评审

2026-12-13 只读评审以 main `b618a5e041a2879d1759baa4e3656e6567da64fa` 为基线；评审确认当前没有非 CTest 的真实产品仿真入口，S1–S4 CLI 与 NET scenario 不能代替，`node_count` 也不能证明实际 Core 数。未改文件、未运行测试；未发现候选方向的产品架构阻断。
