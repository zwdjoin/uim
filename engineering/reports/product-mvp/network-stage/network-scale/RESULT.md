# 多设备真实 Core 网络闭环与规模验证

## 交付内容

新增 `network_scale_demo [1|2|10|100]` CLI，使用真实 C11 Core、Runtime Host、共享 DES、Virtual HAL、VirtualNetwork、Identity 和 Remote Capability。设备数大于一时，Core 0 发现真实邻居、查询 Core 1 的真实 Capability Registry，并发起受限只读温度调用；正常结束时 drain、stop、close 所有实例并输出结构化 JSON。规模 CTest 覆盖 1/2/10/100 Core 本地采样可重复性，以及 2/10/100 个真实网络 Core 的身份发现、远程查询、调用和关闭。

Simulator 使用既有确定性全互联直连拓扑；Core 不读取拓扑。未引入 Mock Core、真实密钥、不可逆远程控制或新的网络产品架构。CLI 错误关闭时保留析构保护；无法安全关闭的实例会报告 unresolved 状态并退出，不释放 UNKNOWN/未静默资源。

## 实测结果

Linux x86_64，GCC/G++ 14.2.0，Debug CLI：

| Core 实例 | 邻居数（Core 0） | 远程 Query/Invoke | Provider 请求/响应 | Core completion 消费 | DES 事件 | 接受消息/送达帧 | 丢帧 | 关闭待处理包 | 墙钟时间 |
|---:|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | 0 | 单实例基线，无远程请求 | 0/0 | 0 | 0 | 1/0 | 0 | 0 | 1.84 ms |
| 2 | 1 | 成功 | 5/5 | 4 | 10 | 6/6 | 0 | 0 | 4.04 ms |
| 10 | 9 | 成功 | 21/21 | 20 | 114 | 14/94 | 0 | 0 | 15.6 ms |
| 100 | 99 | 成功，读数 20,000 milli-C | 201/201 | 200 | 10,104 | 104/9,904 | 0 | 0 | 20.7 s |

100 Core CLI 最终记录 Core allocator peak sum `10,699,232 B`，进程 peak RSS `28,651,520 B`。广播发送按一个接受消息计数，实际对端副本分别计入 delivered frames。100 Core 独立重复运行三次的确定性 digest 均为 `f746fcd1f9991cf4`，远程读数、请求数、事件数、帧数及关闭结果一致；wall time 不属于 digest。

这些数据描述当前本机仿真环境和配置，不构成硬件、功耗、吞吐或生产网络承诺。全互联 Hello 广播带来约 9,900 个对端送达副本，是 100 Core 运行的主要成本。

## 回归与评审

- Debug 全仓构建与 CTest：46/46。
- strict C11/C++17（extensions OFF，`-pedantic-errors`）全仓 CTest：46/46。
- ASan + LSan 全仓 CTest：46/46。
- UBSan 全仓 CTest：46/46。
- CLI 冒烟和不支持规模参数拒绝测试通过。
- 定向网络规模测试验证 2/10/100 个真实 Core 的邻居发现、远程 Capability query/invoke、请求响应一致、无丢帧及安全 stop/close；本地采样重复性覆盖 1/2/10/100。
- 独立技术评审：最终 CLI 错误关闭路径及规模测试针对性复核 PASS；未发现阻断。关闭仍失败时报告未解决实例并避免析构重试/terminate，不强制释放 UNKNOWN 或未静默资源。

原始构建/CTest 输出、每实例结构化统计、CLI 结果、工具版本及 SHA256 汇总均在本目录。PR 最终 Head 的 CI 结果另行记录。正式 REQ/TC、DAG、GATE-M0 和 M0/M1 验收状态不变。
