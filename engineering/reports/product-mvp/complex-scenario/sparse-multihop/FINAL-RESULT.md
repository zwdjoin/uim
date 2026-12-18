# 功能二：稀疏多跳与恢复验证

日期：2026-12-18（本地 Linux）
分支：`feature/sparse-multihop-collaboration`
基线：`a70dc409e6f3eee29b858d5e15ebf116b3b460ce`

## 修复

- 网格认证失败来自本机签名的路由发现帧经 flood 回到源 Core。路由层只对同一源/session/sequence 且内层签名帧 SHA-256 完全相同的本机 loopback 记为重复；字段被篡改时仍进入原有签名和 replay 检查。seen 记录仍受固定容量限制。
- 路由 pending 处理遵守 Core 剩余 Poll 工作预算，报告立即可推进工作和最近期限。Host 服务预算结束后通过 DES 同时刻的后续 delta 继续可运行工作；不会使用墙钟轮询或固定高频 tick。
- 消息消费释放 Core outbound 槽后，网络对有界路由工作做一次 bounded poll；注入丢帧和无接收端分支也通知容量释放。源端离线时不触发新发送，重新上线则通过签名 Hello 恢复邻居并推进工作。
- 链路或端点恢复后，在线且非休眠的两端/直邻通过现有 Core Identity 发送标准签名 Hello。接收端仍由 Core 验签并更新租约；Simulator 不直接写入身份状态。睡眠、未知结果、资源和关闭保护保持不变。

## 真实 Core 场景

| 场景 | 创建/关闭 Core | 任务成功 | 接受/交付帧 | 丢帧 | 待处理 | 摘要 |
|---|---:|---:|---:|---:|---:|---|
| 100-Core chain | 100/100 | 1 | 892/990 | 0 | 0 | `f6cd76a2b22ac8ac` |
| 100-Core ring | 100/100 | 1 | 106/206 | 0 | 0 | `6746a353f30255cb` |
| 100-Core grid | 100/100 | 1 | 727/987 | 0 | 0 | `87cc1635bd21b1ff` |
| 100-Core explicit 100-edge chain | 100/100 | 1 | 892/990 | 0 | 0 | `3df6a5bd2e761e68` |
| 100-Core chain, link partition/recovery | 100/100 | 1 | 10,944/20,842 | 1 expected | 0 | `a4eea0871d02b771` |
| 3-Core configured link down/up | 3/3 | 1 | 1,524/1,923 | 3 expected | 0 | `6bc4d510d47cf4be` |

百核分区场景在 `scenarios/runtime/one-hundred-chain-partition-recovery.json`，以真实 100 个 Core、链形双向链路及中部切断/恢复执行。重复运行摘要相同。正常拓扑均为 0 丢帧；两组故障场景的丢帧是链路断开期间的预期帧失效，统计未隐藏。任务均确定完成，无 UNKNOWN 或未排空帧。

100-Core Grid Debug、ASan/LSan、UBSan 的任务、帧、关闭结果和确定性摘要一致。低层回归包含四节点 2x2 网格源端 loopback、签名 inner frame 篡改拒绝、链上邻居租约过期后的恢复，以及 sleep/wake、多跳、pending/stop 安全测试。

## 全仓验证与独立复核

- Debug：47/47 测试可执行文件通过。
- ASan/LSan（`detect_leaks=1`）：47/47 通过。
- UBSan（`halt_on_error=1`）：47/47 通过。
- strict C11/C++17 ABI smoke/layout 测试通过；既有公开结构和签名未改，仅新增 `uim_core_runtime_identity_wake` 符号。
- 独立技术复核通过：第二次 Core Poll 的 immediate-work 延续、链路恢复双端公告、容量释放后的 bounded route wake 均已确认；未见公告环、忙轮询或安全/资源边界降低。
- 本地环境缺少 `cmake`/`ctest` 命令；复用现有 CMake 生成的 Makefile 完成三种重建，并直接运行全部测试可执行文件。GitHub PR 精确 Head CI 尚待执行。
- macOS 仍为延期 Backlog，本轮未记为通过。

原始最终日志、结构化运行输出及 SHA-256 清单位于本目录。上述是局部产品验证，不更改正式 GATE、DAG、REQ/TC、任务状态或里程碑验收结论。
