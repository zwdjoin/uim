# 功能一：可配置场景与基准输出

## 交付内容

- 新增独立的版本化 JSON 场景格式及严格校验：`schemas/simulation-scenario-v1.schema.json`。
- 新增 `--scenario <file>` 入口；既有 `--devices`、`--tasks`、`--topology` 用法保持兼容。
- 场景支持 1–100 个真实 Core、当前已实现的 Core/温度 Provider 类型、温度能力、每设备资源、拓扑/链路/延迟/丢包/重复/重排、远程温度任务、虚拟时间事件及虚拟能耗配置。v1 不声明尚未实现的湿度/气压能力。
- 记录输入摘要、随机算法及种子、外部事件顺序、任务和运行结果摘要。确定性摘要排除墙钟、RSS 和内存地址。
- 输出初始化、发现、任务执行、关闭墙钟时间；Core allocator、Host、DES、HAL、VirtualNetwork、其他存储容量估算和进程峰值 RSS；Provider 请求/响应及内部/外部 completion；网络流量、丢包、排队、任务观察时间和虚拟能耗。
- 资源分项在仿真结束、关闭排空之前采集。Core allocator 和进程峰值 RSS 为运行时测量；基础设施分项是容量估算，使用 `storage_is_capacity_based=true` 标记，不代表分配器峰值追踪。
- 增加 100 个真实 Core 的链式场景基线和回归用例；该基线不含业务任务，不代表稀疏多跳业务已通过。

## 可重复样例与基线

### 3-Core 真实远程温度任务样例

`scenarios/runtime/three-device-chain.json` 使用 3 个真实 Core（2 个温度 Provider、1 个 core-only relay）、链式拓扑、1 个只读远程任务及 2 次断链/恢复事件。Linux/x86_64、本地 Debug 运行：

- Core 创建/关闭：3/3；任务成功/失败/UNKNOWN：1/0/0。
- Provider 请求/响应：101/101；内部 completion 消费：0；外部 completion 消费：100。按 Runtime 原有统计定义分别输出。
- 输入摘要：`e90c130bfdc47857`；结果摘要：`8c72e466205b0269`。两次独立运行摘要一致；墙钟和 RSS 不在摘要中。
- Core allocator 峰值之和：310,992 B；容量估算合计：710,782 B（Host 77,295 B、DES 21,192 B、HAL 136 B、VirtualNetwork 299,496 B、其他 1,671 B，加 Core allocator 峰值）。进程峰值 RSS 单独测量，约 6.22 MB，未进入摘要。
- 此故障样例丢弃 2 帧，排空后待处理帧为 0；正常 legacy CLI 仍要求 0 丢帧。
- 任务观察延迟为 1,000 ns 的轮询上界，不代表精确完成时间。能耗是可配置虚拟模型值，不代表真实硬件功耗。

### 100-Core 空任务链式实例化基线

`scenarios/runtime/one-hundred-chain-baseline.json` 创建 100 个真实 C11 Core，使用链式 VirtualNetwork 并正常关闭：

- Core 创建/关闭：100/100；事件 1,193；接受/交付/丢弃帧：600/1,188/0；关闭后待处理帧：0。
- Core allocator 峰值之和：13,206,496 B；Host、DES、HAL、VirtualNetwork 与其他分项容量估算分别为 3,194,196、1,616,232、3,240、23,525,000、21,556 B；合计计量 41,566,720 B。
- 进程峰值 RSS：47,046,656 B（约 44.9 MiB）。这些是本机单次基线，不是性能门槛或业务负载结果。
- 初始化/发现/空任务执行/关闭阶段约 89.8/92.3/171.6/43.6 ms，总计约 402.7 ms；墙钟结果会变化。
- 虚拟传输能耗模型计数：发送 600 μJ、接收 1,188 μJ。不是硬件功耗测量。
- 输入摘要 `f879d4135411e8cb`，确定性摘要 `862c4806a42ddb09`。

完整两次 3-Core 重复摘要、3-Core 和 100-Core JSONL 输出、工具版本、构建及 CTest 原始日志、SHA256 清单均保存在本目录。

## 验证

- Linux Debug 全仓构建：通过，严格 C11/C++17。
- 全仓 CTest：Debug、ASan/LSan、UBSan 各 63/63 通过；新增测试实际创建并关闭 100 个 Core。
- 场景解析及 CLI 集成覆盖版本、非法配置、容量边界、支持的拓扑、确定性随机配置、事件排序、3-Core 链式任务闭环及 100-Core 链式实例化。
- 新 JSON Schema 的 3-Core 和 100-Core 样例校验通过。
- `tools/bootstrap/validate.py` 结构检查为 PASS；输出仍报告历史 source freeze 和正式产品验收为 BLOCKED。未修改这些状态，也未将本地功能验证称为正式验收。
- macOS 未运行，仍为延期验证 Backlog。

## 评审和限制

独立技术复核发现并修复了一处场景时长校验缺陷：原预算漏计每个 Provider 查询轮询窗口；现将 Provider 查询与并发任务批次的最低虚拟推进窗口纳入校验，并增加短时长负向解析测试。修正后的针对性复核确认阻断已关闭。剩余非阻断限制：长链路由发现可能需要超过每个 Provider 查询按 1,000 ns 计入的最小预算；该校验防止已知短时长场景越过期限，但不保证所有拓扑任务都能在给定期限完成。基础设施资源分项为容量估算；core-only relay 内部仍构造一个不注册、不公开且不启动周期源的温度 Provider 占位对象。

多节点场景的远程任务尚未证明可完成：诊断试验中 10/100-Core 任务保持 SUBMITTED，结果不可消费且安全关闭返回 BUSY。100-Core 样例因此只验证实例化、链路活动和关闭，不包含任务；多跳/任务集成在后续功能切片修复和重新验收。

本结果仅记录本地功能开发及测试，不更改正式 GATE、DAG、REQ/TC、M5 或里程碑验收状态。代码变更仍待 PR、最终 Head CI 及普通合并。
