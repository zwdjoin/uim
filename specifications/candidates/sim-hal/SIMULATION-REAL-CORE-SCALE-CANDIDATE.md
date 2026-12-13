# 真实 Core 1/2/10/100 规模验证候选契约

**状态：候选，待维护者批准；不授权产品实现或宣称通过。** 基线 UIM main `b618a5e041a2879d1759baa4e3656e6567da64fa`。

## 产品目标与来源

实际运行 1、2、10、100 个真实 C11 Device Core，复用已集成 C++17 Runtime Host、真实 Timer/Operation/Producer、DES、HAL-001 和虚拟温度 Provider。来源为已确认 Simulator 0.1 的 100 个真实 Core 目标；100 Mesh 节点实验不能替代。

## 场景与采集接口

复用 `SimulationRuntimeSession`，每档输入固定设备数量、唯一设备 owner/provider、共享非零 domain/epoch、虚拟时长、周期和确定性温度输入。Session 提供可查询统计结果供一个新 scale test 收集；不添加测试专用公共 ABI。固定输入重放的摘要包含规范化设备序号、样本序号、虚拟时刻、温度和 outcome；排除墙钟、进程地址及 opaque IDs。

## 精确最大写集

新增：`tests/platforms/test_simulation_runtime_scale.cpp`。

修改：`tests/platforms/CMakeLists.txt`。

本候选依赖且复用 Demo/Session 中的 exact metrics；不允许修改 Core 或 Simulator 产品代码路径以便注入 Mock Core。

## 资源与指标口径

逐项记录：

- 创建、启动、关闭成功的真实 Core 数，必须与目标档位相等。
- 每 Core allocator callback current/peak bytes 及跨实例总和。
- 每 Host request/result/sample 固定 buffer bytes；共享 DES event heap、HAL slot capacity/估算字节；受跟踪总内存。
- OS 进程 RSS 如可读取单独列出来源/口径，不把 Core allocator bytes 冒称全进程或每实例总内存。
- DES dispatched events、Provider requests/responses/failures、Operation completions、样本数、unique keys、duplicates/losses。
- 每设备隔离结果、stop/drain/close/destroy 结果。
- monotonic wall duration、events/s、samples/s、virtual-ns/wall-second；墙钟不得输入模拟逻辑。
- 编译器/构建类型/主机配置、重复运行摘要和原始日志/校验和。

## 可执行验收

1. 以 1/2/10/100 参数对 Session 各运行真实 Core，不仅依赖 CTest 测试入口。
2. 每档 actual created/running/closed Core count 与目标严格一致。
3. 成功确定性场景中请求、响应、completion、样本一致可对账；unique `(device, operation_sequence)` 无重复/丢失。
4. 多实例不共享 Core handles、Operation/Provider result、wake token 或 allocator budget。
5. 同输入两次的规范化摘要相同；墙钟数据可以不同。
6. 全实例 drain/close/destroy 成功；完整 strict C11/C++17、Debug 与 ASan/LSan/UBSan（适用时）。
7. 原始日志关联精确测试提交；没有阈值或实测值前不得宣称 100 Core 性能通过。1000 Core 不在范围内。

## 正式依赖与状态

依赖 Session/Demo 与生命周期切片是实施顺序建议，不添加正式 DAG 边。当前 `scenarios/acceptance/device_*.yaml` 是未冻结 NET scenario，不作为真实 Core 规模测量。报告不会自动令 M0/M1 或 REQ/TC accepted。

## 独立技术评审

2026-12-13 只读评审确认当前只有两 Host 共享 DES 的测试，无 10/100 Core 证据；现有 acceptance YAML 的 node_count 是网络场景资产，不代表 Core count。评审建议精确分开 Core allocator、Host buffers、DES/HAL pool 和 OS RSS，并对规范化重放排除地址与 wall time。未改文件、未运行测试。
