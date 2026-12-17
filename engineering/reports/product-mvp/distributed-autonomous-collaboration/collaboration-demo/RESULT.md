# 分布式协作 Demo 实测

- 被测实现提交：`0339a711b1f589227ae6c8adf7c01c66e266292c`。
- 本地构建工具：MAEF 工作区提供的 CMake/CTest 4.5.1，GCC/G++ 14.2.0；项目按 strict C11/C++17 构建。
- 每种配置均运行真实 C11 Core、Runtime Host、Simulator、DES、Virtual HAL 和 Core Provider/Capability/Task 路径；没有用 Mock Core。
- 设备规模场景默认按产品演示选择 FullMesh（1台）、Chain（2/3台）、Star（10/100台）；100 Core 只测 Star，不代表100节点多跳链路验证。
- 温度 Provider 使用现有确定性虚拟输入；虚拟能耗明确是模型：每个接受 TX 帧和送达 RX 帧各 1 uJ，不代表真实硬件功耗。
- `task_virtual_observation_delay_ns` 是任务分配到首次结果轮询观察的虚拟时间，使用每批 1000 ns `run_until` 窗口，**只是观察上界，不是精确的请求到完成延迟**。

## 本地回归

| 配置 | 结果 | 原始日志 |
|---|---:|---|
| Debug 全仓 CTest | 59/59 | `debug-ctest-0339a71.log` |
| ASan + LSan 全仓 CTest | 59/59 | `asan-ctest-0339a71.log` |
| UBSan 全仓 CTest | 59/59 | `ubsan-ctest-0339a71.log` |

每轮构建日志与运行 JSONL 均按被测实现 SHA 保存；本目录的 `SHA256SUMS-0339a71.txt` 可校验这些文件。以上均为本地产品验证，不是 MAEF Runner 证据或正式验收。

## 实际规模运行

| Core | 拓扑 / 任务 | 完成 | Provider 请求/响应 | 外部 completion 消费 | Core allocator 峰值合计 | 进程 RSS 峰值 | 总墙钟 | 结果摘要 |
|---:|---|---:|---:|---:|---:|---:|---:|---|
| 1 | full / 0 | 0 成功，0 失败，0 UNKNOWN | 0/0 | 0 | 3440 B | 3649536 B | 0.000 s | digest `57a3e9bec8b15e24`, 关闭 `ok`, 丢帧/待处理 `0/0` |
| 2 | chain / 1 | 1 成功，0 失败，0 UNKNOWN | 41/41 | 40 | 207136 B | 5496832 B | 0.096 s | digest `e43f6c6bf0ff0ef8`, 关闭 `ok`, 丢帧/待处理 `0/0` |
| 3 | chain / 2 | 2 成功，0 失败，0 UNKNOWN | 92/92 | 90 | 311088 B | 5627904 B | 0.243 s | digest `bf6a617ca9434c0d`, 关闭 `ok`, 丢帧/待处理 `0/0` |
| 10 | star / 8 | 8 成功，0 失败，0 UNKNOWN | 1008/1008 | 1000 | 1045104 B | 6414336 B | 0.023 s | digest `bf7ec517626bf0c1`, 关闭 `ok`, 丢帧/待处理 `0/0` |
| 100 | star / 8 | 8 成功，0 失败，0 UNKNOWN | 10008/10008 | 10000 | 13215904 B | 19914752 B | 0.661 s | digest `99c714362f89c4ab`, 关闭 `ok`, 丢帧/待处理 `0/0` |
| 100 | star / 8 | 8 成功，0 失败，0 UNKNOWN | 10008/10008 | 10000 | 13215904 B | 19914752 B | 0.698 s | digest `99c714362f89c4ab`, 关闭 `ok`, 丢帧/待处理 `0/0` |

100 Core 两次运行的确定性 digest 相同；墙钟、RSS 和阶段耗时可自然波动。

## 统计口径

- `provider_requests`/`provider_responses` 为所有 Core 的 Provider Operation 请求和响应。
- `external_completions` 为外部消费的完成通知；Demo 汇总字段中的 `internal_completions` 来自 Runtime Session 内部消费计数。
- `core_allocator_peak_sum_bytes` 是所有 Core allocator 峰值之和；`accounted_storage_bytes` 是 Session 可计量自有存储，`process_peak_rss_bytes` 是操作系统进程峰值 RSS，三者口径不同。
- `duplicate_task_submissions` 只表示这个 Demo 客户端未重复提交任务；网络重复/重放计数不是该字段。
- 当前成功场景没有任务 UNKNOWN/失败，也没有帧丢弃或待处理包；这些不构成丢包、断链、权限负测覆盖。
