# 自主任务分配与恢复

- 分支：`feature/autonomous-task-assignment`，基于主线 `f1d331c06acca7680a0ad8edb7a9da6f6ce2a156`。
- 实现提交：`a8cc83b60cb265c954266924de9ecde5c3624064`。该切片待独立产品 PR 集成，阶段计数保持 3/5。
- 验证平台：Linux x86_64，GCC/G++ 14.2，strict C11/C++17，无语言扩展。
- 本地验证不代表 MAEF Runner 执行或正式任务验收；正式 DAG、REQ/TC、GATE-M0/M3 和 M0/M1 状态不变。

## 产品行为

Core Task Manager 从仍有效的认证远端 Capability 缓存和同一设备/会话的资源缓存选择执行端。目标必须仍为 RUNNING，并有可用内存、Operation 容量和 completion 预算。资源未知或过期时任务留在 QUEUED；刷新状态后可重试分派。

选择顺序按剩余 Operation 容量（扣除本地已分配的同设备任务）、可用内存、逻辑 Device ID 和 remote token 确定性排序。执行复用已有认证远程 Capability invoke。当前协议只覆盖无参数只读温度读取；非空任务描述不改写、不丢弃，保持未分派。没有自动重试。

新版本化 assignment view 提供目标设备、会话代次和远端请求 ID，不改变既有 ABI 结构。没有远端取消握手时取消返回 BUSY；本地 deadline、超时或未知响应不会假设远端未执行，会保留 UNKNOWN 和任务资源。认证且关联正确的迟到终态可更新任务；结果消费前任务不可释放。

Task-owned 远程响应在 Runtime 接收时按 request ID、来源设备和 session generation 直接同步至任务的有界结果槽；普通或不匹配响应仍在公开响应队列。批量取消 Timer 成功后同步清除 Task Timer 所有权，避免后续释放因陈旧 Timer 句柄而阻止关闭。

## 专项验证

- 两个真实 Core：由新鲜 Capability 和资源缓存选取远端 Provider 并消费真实结果。
- 资源快照过期时保持 QUEUED；刷新后可分派。
- 三设备链式拓扑：通过真实 Core、多跳 Runtime 路由完成任务。
- deadline 到期后任务进入 UNKNOWN；认证迟到响应可解析结果；未消费前释放被拒绝。
- 分派后无远端取消协议，取消返回 BUSY。
- 通用远程响应未读取时，Task Invoke 仍推进任务状态；保留的三个 Query 响应仍可从原队列读回。
- 带未来 deadline 的任务在 quiesce 和 bulk timer cancel 后可释放，Runtime 可安全关闭。
- C/C++ assignment ABI 大小及字段布局断言通过。
- 实际 100 Core 并发回归场景在远程 Capability 测试中运行并关闭全部 Core；输出数据仍属于本地测试证据。

## 验证结果

实现提交 `a8cc83b60cb265c954266924de9ecde5c3624064` 的当前源码：

- Linux strict C11/C++17 Debug 全仓 CTest：57/57 通过。
- ASan + LeakSanitizer 全仓 CTest：57/57 通过，`detect_leaks=1`。
- UBSan 全仓 CTest：57/57 通过，`halt_on_error=1`。
- 独立只读技术复核针对该精确实现提交通过，无剩余阻断；复核者未运行测试。
- 原始构建/CTest 日志与 SHA256 位于本目录，清单为 `sha256sums.txt`。
- 旧文件 `asan-lsan-ctest.log` 是较早尝试，保留作历史记录；本次最终证据为 `asan-ctest.log`。
- macOS 验证仍为延期 Backlog，不记为通过。

产品 PR #76 已创建。PR 创建后的初始 Head `4cc804cc67af359b4b83859180ed9fa50ac4e884` 的 run `50097823323` 曾处于运行中；随后恢复记录更新形成 Head `464f15e98286b29fa1bb52a898e2d89a539e9f98`，其 run `50098357964` 在最近一次查询时运行中。后续提交/状态变化需重新核对 PR 最新 Head 与对应 CI。独立评审和本地测试不能代替 GitHub CI、受保护分支条件或正式验收。

## 阶段与后续

授权来源为当前维护者明确批准的“分布式自主协作阶段”五项功能及 MAEF 0.3.25 限定本地执行例外。期限按保守界限不晚于 `2026-12-31T00:00:00Z`，或五个产品 PR 交付孰先结束，不延期。当前已合并产品功能 PR 计数 3/5。

下一步提交并推送本功能分支，创建独立产品 PR；精确 Head 的 CI、评审和普通合并门禁满足后，更新计数至 4/5，直接继续第五项分布式协作 Demo 和规模验证。MAEF `progress recover` 的历史 `NEEDS_REVALIDATION` 诊断继续保留；其 upstream Issue #117 已存在，本地授权的产品执行不声称正式 MAEF 调度或恢复验收。
