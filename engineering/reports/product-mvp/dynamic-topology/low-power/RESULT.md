# 低功耗睡眠与虚拟能耗验证

## 本地实现检查点

- 功能：大规模低功耗网络阶段第 4 项，受控设备睡眠/唤醒、最低限度的邻居协调及可配置虚拟能耗。
- 分支：`feature/low-power-network`，基于合并主线 `eafde42d022a28b4a44d867f732f4c6ab0873f0e`。
- 实现源文件：`platforms/simulation/runtime_session.cpp/.hpp`、`platforms/simulation/virtual_network.cpp/.hpp`；新增回归在 `tests/platforms/test_simulation_runtime_session.cpp`。
- 本地完整测试通过后、提交前源码状态尚未形成 commit；测试日志是本工作树源码状态的原始构建与运行输出，PR 最终 Head 还须执行 CI。

## 功能和边界

睡眠只关闭模拟网络端点；真实 C11 Core、Runtime Host 和本地定时器继续运行。每次睡眠需提交非零有限时长；DES 唤醒事件以设备索引和代次标记，恢复端点后触发 Core 身份发现，路由通过已有认证发现机制恢复。手工网络上线不能抢占定时唤醒。Session 停止会取消仍排期的唤醒事件，并保留既有 Core/Host 的安全关闭条件。

协调器只读取各 Core 提供的认证、租期内邻居身份列表，并在最多 100 个实例的固定容量视图中检查候选休眠是否会拆开其直接认证邻居。未知、单向或无法映射的邻居观察保守拒绝；不会读取 VirtualNetwork 链路/配置拓扑，也不把该检查作为 Core 的全局路由判断。三节点链的中继休眠会被否决，叶节点休眠获准。

虚拟能耗按确定性账本计量：每个被介质接受的 Core 帧计 TX；每个成功送达端点的帧计 RX；每次 Host 身份/服务/唤醒服务入口按配置计 compute；awake 和 sleep 基线分别按 `µW × 虚拟 ns / 1,000,000,000` 积分成整数 µJ，并保留分数余数。TX/RX/compute 活动费用加到基线费用上。所有累加饱和。参数是可配置的虚拟模型，未经硬件校准，不能解释为真实设备功耗或续航估算。

## 验收结果

- 三节点链：关键中继睡眠收到 `Busy` veto；叶节点可睡眠，端点离线期间本地 Core 样本仍产生。
- 定时唤醒：按 DES 时间恢复在线状态并重新发送认证发现；认证多跳路径恢复后端到端消息成功。
- 能耗：TX、RX、compute、idle、sleep 五类均非零；TX/RX 与网络接受/送达帧计数一致；1000 ns 的 1,000,000 µW 睡眠区间计得 1 µJ。
- 关闭：安排中的唤醒被安全取消；Core 全部正常关闭；关闭后历史睡眠与能耗统计保留；`devices_sleeping` 表示关闭瞬间仍在睡眠的实例数，不代表活动 Session 当前值。
- Debug、ASan/LSan、UBSan 的完整 CTest 均 51/51 通过。Linux/macOS CI 仍以最终 PR Head 为准；macOS 是本阶段延期验证项，未记为通过。

## 原始证据

`debug-build.log`、`debug-ctest.log`、`asan-build.log`、`asan-ctest.log`、`ubsan-build.log`、`ubsan-ctest.log` 保存三套本地完整构建与全仓回归输出；同目录 `SHA256SUMS` 保存各文件摘要。摘要不替代精确 PR Head CI。

正式 GATE-M0、DAG、REQ/TC、正式任务状态及 M0/M1 验收未改变；本结果不构成正式验收。
