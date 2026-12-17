# 可配置拓扑与性能基线

当前功能一开发分支的验证记录。产品 PR 尚未创建；正式 GATE-M0、任务 DAG、REQ/TC 和 M0/M1 验收状态未改变。macOS 验证仍属延期 Backlog。

## 实现结果

- Runtime Session 支持 FullMesh（默认，旧行为）、Chain、Ring、Grid、Star 和 Explicit 无向稀疏链路；Core 只看到真实消息，不读取 Simulator 拓扑。
- CLI 兼容旧位置参数及其 JSON 字段，新增拓扑、阶段耗时、资源分类、外部/内部 completion 口径。
- 100 Core 全互联启动耗时的原瓶颈是 VirtualNetwork 为广播副本分配包槽时反复线性扫描整个固定包池。新增固定容量空闲槽栈后，单个包槽取还为 O(1)，无需增加资源上限。
- 统计采用 Core allocator 各实例 peak 的求和、Host/DES/HAL/VirtualNetwork/Session 自有 backing storage 估算，以及进程 peak RSS。`accounted_owned_estimate` 是这些口径的总和，不代表同一时刻物理内存峰值。VirtualNetwork 分项含端点、链路矩阵、包槽和空闲索引 backing storage；pump 的瞬态标准库临时 vector 和分配器元数据不纳入分类估算，进程 peak RSS 单独捕获。
- Provider 请求/响应统计包含采样与一次远程 Invoke：100 Core 为 201/201；外部 completion 消费对应 200 个采样结果，内部 completion 消费为 1 个远程 Invoke。关闭前统计被 Session 吸收并保留，旧 `completions_consumed` 仍是外部计数兼容别名。

## 真实运行数据

Linux Debug、本地真实 C11 Core + C++17 Simulator/DES/HAL/VirtualNetwork；每行是一个独立进程输出，时间为观测值，不是性能门槛。详细原始输出见 `network-scale.jsonl`；优化前记录见 `pre-optimization-baseline.jsonl`。

| 场景 | Core | 链路 | 总 wall time | Identity discovery | Core allocator 峰值和 | VirtualNetwork backing 估算 | RSS peak | Provider req/res | 外部/内部 completion | 丢包 | Digest |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| FullMesh 优化前 | 100 | 4,950 | 19.675 s | 1.319 s | 10,699,232 B | 11,485,368 B | 28,667,904 B | 201/201 | 0/0（旧统计缺口） | 0 | `9eac6613dad356d4` |
| FullMesh 优化后，run 1 | 100 | 4,950 | 1.317 s | 1.232 s | 10,699,232 B | 11,566,200 B | 28,659,712 B | 201/201 | 200/1 | 0 | `9eac6613dad356d4` |
| FullMesh 优化后，run 2 | 100 | 4,950 | 1.398 s | 1.293 s | 10,699,232 B | 11,566,200 B | 28,667,904 B | 201/201 | 200/1 | 0 | `9eac6613dad356d4` |
| Chain | 100 | 99 | 70.6 ms | 25.2 ms | 10,699,232 B | 304,664 B | 16,605,184 B | 201/201 | 200/1 | 0 | `f77a8e1bd7117dc7` |
| Ring | 100 | 100 | 75.0 ms | 27.1 ms | 10,699,232 B | 304,664 B | 16,605,184 B | 201/201 | 200/1 | 0 | `b738b96ce3efe8a3` |
| Grid | 100 | 180 | 97.0 ms | 48.8 ms | 10,699,232 B | 460,248 B | 16,932,864 B | 201/201 | 200/1 | 0 | `a6dc84cd6abe2c0c` |
| Star | 100 | 99 | 69.9 ms | 24.1 ms | 10,699,232 B | 304,664 B | 16,605,184 B | 201/201 | 200/1 | 0 | `3a1b8e080919dbbc` |

全互联优化前后 digest 一致，说明确定性业务结果未改变。CLI 支持并已实跑 1、2、10、100 Core；明确稀疏链路另实跑 3 Core。全互联 100 Core 的 wall time 约下降 15 倍，初始化由 18.34 s 降至 74.6 ms，瓶颈转为约 1.2–1.3 s 的身份发现/消息处理。拓扑场景的资源差异主要来自为全互联保留的大包池及稠密广播工作量；Sparse CLI 按边数配置有界包池。

该规模运行是确定性单进程 DES：多个 Core 的周期业务在同一仿真会话中交错处理，不能据此宣称多 OS 线程/真实设备并发负载。远程 Capability 采样调用仍为一个调用者访问一个 Provider；本阶段第五项将验证多调用者/多 Provider 并发工作负载。

## 验证

- Linux GCC 14.2.0；项目强制 C11/C++17 且关闭扩展，新增 Simulator 目标使用 `-Wall -Wextra -Wpedantic -Werror`。
- Debug 全仓 CTest：48/48。
- ASan + LeakSanitizer 全仓 CTest：48/48，`detect_leaks=1`。
- UBSan 全仓 CTest：48/48，`halt_on_error=1`。
- 既有 Core/C/C++ ABI 测试均包含在上述全仓回归中；未更改公共 ABI 头文件。
- 独立只读技术评审：无阻断问题。建议保留 JSON 旧字段、覆盖默认网格并断言关闭后的统计保留；均已落实。瞬态 vector 不纳入分类估算的范围已在本报告明示。
- macOS：延期 Backlog，本地没有 macOS Runner，未执行、未通过。

工具版本、原始 build/CTest 输出及 SHA256 位于同目录。
