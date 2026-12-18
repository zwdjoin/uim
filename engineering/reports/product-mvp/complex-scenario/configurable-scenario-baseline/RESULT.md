# 功能一：可配置场景与基准输出

## 交付内容

- 新增独立的版本化 JSON 场景格式及严格校验：`schemas/simulation-scenario-v1.schema.json`。
- 新增 `--scenario <file>` 入口；既有 `--devices`、`--tasks`、`--topology` 用法保持兼容。
- 场景可配置 1–100 个真实 Core、当前已实现的 Core/温度 Provider 类型、温度能力、每设备资源、网络拓扑/链路/延迟/丢包/重复/重排、远程温度任务、虚拟时间事件及虚拟能耗参数。v1 暂不声明尚未实现的湿度/气压能力。
- 记录输入摘要、随机算法及种子、外部事件顺序、任务和运行结果摘要。确定性摘要排除墙钟、RSS 和内存地址。
- 输出初始化、发现、任务执行、关闭墙钟时间；Core allocator、Host、DES、HAL、VirtualNetwork、其他容量估算和进程峰值 RSS；Provider 请求/响应及内部/外部 completion；网络流量、丢包、排队、任务观察时间和虚拟能耗。
- 测量资源分项在仿真结束、关闭排空之前采集。除 Core allocator 指标和进程峰值 RSS 外，基础设施分项是容量估算，明确以 `storage_is_capacity_based=true` 标记，不代表分配器峰值追踪。

## 可重复样例

`scenarios/runtime/three-device-chain.json` 使用 3 个真实 Core（2 个温度 Provider、1 个 core-only relay）、链式拓扑、1 个只读远程任务及 2 次断链/恢复事件。Linux/x86_64、本地 Debug 运行报告：

- Core 创建/关闭：3/3；任务成功/失败/UNKNOWN：1/0/0。
- Provider 请求/响应：101/101；内部 completion 消费：0；外部 completion 消费：100。计数按 Runtime 原有统计定义分别输出。
- 输入摘要：`e90c130bfdc47857`；结果摘要：`8c72e466205b0269`。两次独立运行摘要一致；墙钟和 RSS 不在摘要中。
- Core allocator 峰值之和：310,992 B；容量估算合计：710,782 B（Host 77,295 B、DES 21,192 B、HAL 136 B、VirtualNetwork 299,496 B、其他 1,671 B，加 Core allocator 峰值）。进程峰值 RSS 是单独的运行时测量值，未用于摘要。
- 此故障样例丢弃 2 帧，排空后待处理帧为 0；正常 legacy CLI 仍要求 0 丢帧。
- 任务观察延迟为 1,000 ns 的轮询上界，不代表精确完成时间。能耗是可配置虚拟模型值，不代表真实硬件功耗。

完整 JSONL 样例、工具版本、重复运行证据、CTest 原始日志和 SHA256 清单见本目录。

## 验证

- Linux Debug 全仓构建：通过，严格 C11/C++17。
- 全仓 CTest：Debug、ASan/LSan、UBSan 各 62/62 通过。
- 场景解析及 CLI 集成：已覆盖版本、非法配置、容量边界、支持的拓扑、确定性随机配置、事件排序和链式闭环。
- 新 JSON Schema 与示例文件校验：通过。
- `tools/bootstrap/validate.py` 结构检查为 PASS；其输出仍报告历史 source freeze 与正式产品验收为 BLOCKED。未修改这些状态，也未将本地产品验证描述为正式验收。
- macOS 未运行，仍为延期验证 Backlog。

## 评审和限制

独立技术复核未发现阻断缺陷。评审记录的非阻断项：资源分类是容量估算；core-only relay 内部仍构造一个不注册、不公开且不启动周期源的温度 Provider 占位对象。

本结果仅记录本地功能开发及测试，不更改正式 GATE、DAG、REQ/TC、M5 或里程碑验收状态。代码变更仍待 PR、最终 Head CI 及普通合并。
