## 2026-12-02 自主分布式路由检查点

活动 worktree `/workspace/uim-energy-experiment`，分支 `feature/s4-energy-aware-routing`。PR #16/#17 已合入；PR #18 的 Ubuntu、macOS、产品批次、ASan、UBSan 检查均通过，PR 无评审，GitHub 当前报告可合并；分支保护规则不可读，未合并。PR #19 已推送冷启动增量，新头 CI 正在运行，尚无正式评审。PR #20/#21 开放，最近查询 CI 通过。

新增实验在 `experiments/mvp-s3/mesh.{hpp,cpp}`，100 节点演示/策略对照在 `experiments/mvp-s4/{autonomous_routing_demo.cpp,distributed_routing_comparison_demo.cpp}`，测试在 `experiments/mvp-s4/tests/test_distributed_routing.cpp`。路由使用按需路径向量 RREQ/RREP，无预置完整路径；每个模拟节点在 C++ Mesh 持有局部表。100 节点链形 99 跳成功，发现更新99条、路由控制 TX/RX 各198、确定性重放一致；100 节点环发现1跳和99跳路径，关闭直连后经99跳路径恢复；10×10网格发现并投递18跳路由。冷启动时首条未知路由业务包在每设备有界缓存中等待发现并自动投递：默认每节点最多16条，使用路由租期，到期及满队列有显式统计。100节点链 Demo 不发 Hello、不预先调用发现，冷启动消息仍完成99跳投递且双跑一致。输出与三种构建日志见 `engineering/reports/product-mvp/s4-100network/run8/`。

策略包含最短、能量、链路质量和能量+质量。低电量中继环形对照：最短投递11/100、能耗123,850 μJ、单位成功11,259 μJ；能量感知投递100/100、能耗782,400 μJ、单位成功7,824 μJ。更高总能耗来自更多成功消息；匹配高能量条件下策略相同（两者100/100、782,400 μJ）。详见 `engineering/reports/product-mvp/s4-100network/RESULT.md`、`run7/`。

最终本机 Linux/GCC Debug/ASan（泄漏检查开启）/UBSan：S3 Debug 2/2；S4 冷启动路由、100节点 Demo、公平策略对照各3/3，路由逻辑独立复审无阻断；`git diff --check` 清洁。C11 ABI v1 的 HAL/Provider 没有网络收发接口，因此当前发现与路由表仍仅在 C++ Mesh 模拟代理，不是硬件 Core 能力。随机拓扑长期耗尽和正式验收尚未完成。PR #18 未合并，PR #19 冷启动增量已推送、CI 正运行且待评审，PR #20/#21 最近检查通过。后续真实 Core/HAL 路由需另行授权版本化传输接口。

## 当前检查点（2026-12-01）

最新已核对主线是 PR #15 集成后的 `main`，提交 `7e121940ea6638999e59b11eb6285adf1f6e71f9`。PR #9–#15 已合并。S1 单设备 CLI、S2 双设备通信、S3 十节点组网、S4 百节点共网和路由恢复均已进入 main；不应按下方历史交接重复判断为未实现。

能耗基础实验 worktree：`/workspace/uim-energy-experiment`，分支 `feature/s4-energy-experiment`，PR #16。当前休眠/唤醒 worktree：`/workspace/uim-sleep-wake`，分支 `feature/s4-sleep-wake-experiment`，基于 PR #16 head，并已推送为叠加 PR #18。PR #16 的 Linux product-batch 和 sanitizer 已通过，macOS bootstrap 排队；PR #17 的 GitHub Actions 全部通过；PR #18 的 Actions 已排队。PR #18 应在 PR #16 合入后再进入 main。

本轮在 Simulator Mesh/S4 实验层添加每设备独立能源账本及可配置的初始能量、TX/RX/采样费用、idle/sleep 功率；使用虚拟纳秒作确定性积分，分别保留 idle/sleep 的余数。Mesh 实际采样、Hello/数据发送、转发和接收事件会记账。余额不足时拒绝本次动作，不扣未完成动作费用，增加 `drop_energy` 和账本拒绝计数；低电量本身不自动切换休眠状态。功率上限为 1 W，所有值是实验参数，不是硬件标定值。Core ABI、冻结 Schema、strict 和正式验收文件均未改。

本轮运行结果：100 个真实 Device Core 同一 Mesh，99 跳消息成功，节点离线后恢复并重新送达；通信统计 tx=447、rx=886、forwarded=244。全网初始/剩余能量为 100,000,000/99,909,925 μJ，TX/RX/sample/idle 分别消耗 44,700/44,300/75/1,000 μJ，sleep=0、能量拒绝=0；节点 1 剩余 999,165 μJ。重复运行比较全部 100 个节点的账本及全网总计，结果一致。

本机 Linux/GCC 测试：S1 CLI Debug 15/15；S2 Debug 1/1；S3 Debug、ASan、UBSan 各 2/2；S4 Debug、ASan、UBSan 各 3/3。报告补充及演示输出在 `engineering/reports/product-mvp/s4-100network/RESULT.md` 和 `run2/`。独立代码审查没有发现阻断项；已补多节点初始电量总和溢出测试。

正式 M0/M1 和完整 S4 仍未验收。能耗与休眠实现仍属实验，不表示正式能源任务状态或验收结论改变。下一步跟进 PR #16 与 #18 的检查/审核；PR #17 独立增加 S1 CLI 日常 CI 覆盖。随后优先推进低功耗邻居发现。

---

## 历史检查点（仅保留当时状态与证据，不再代表当前 main）

2026-12-01 UIM恢复检查点。S1 PR #9 和 S2 PR #10 已合入 main；S3 十节点 PR #11 已合入 `feature/product-s2`，尚未进入 main。S4 PR #12 原为独立采样草稿，当前仍未合入。

MAEF 最新稳定 main 为 `3e404f7613907db9b980e35a84310825c25609f6`。PR #13 将 UIM 项目级 Skill 与该版本同步；本次核对其 56 个 runtime 文件摘要及 6 个 Skill 文件摘要全部匹配。当前会话已加载的 `maef-native-development` 内容与 PR #13 Skill 文件逐字一致。PR #13 仍 open；其 `freeze-readiness` 失败来自正式源冻结和候选验收缺失，strict 行为保持原样。正式 M0/M1 状态不变。

S4 网络实验实现提交：`d6a8108e905d39fcded8f123a05f018c16fed3e2`，分支 `feature/product-s4-partial`。100 个独立 Device Core 在同一个显式 `{max_nodes=100,max_neighbors=10}` Mesh 配置下以链形拓扑共网；局部 hello 邻居发现、99 跳消息传递、50 号节点离线阻断及恢复后重新发现/投递均通过。相同的内存命令序列在两个新 Mesh 实例上重放，投递记录和所有通信统计一致。不是持久化事件日志回放。

该提交的 S2 Debug/ASan/UBSan 各 1/1；S3 和 S4 在 Debug/ASan/UBSan 各 2/2，ASan 默认泄漏检测启用。原始输出和 Demo 结果在 `engineering/reports/product-mvp/s4-100network/run1/`，摘要在 `engineering/reports/product-mvp/s4-100network/RESULT.md`。S4 能耗模型及预算仍暂缓；100 节点网络实验不代表完整 S4 或正式 M0/M1 验收。

产品实现和本轮证据已推送到既有 `feature/product-s4-partial`；PR #12 已更新并转为 ready for review，未合并。CI 分层已单独推送到 `ci/daily-formal-gates` 并创建 PR #14；Ubuntu bootstrap、S2 Debug、S2 ASan/UBSan 检查通过，macOS bootstrap 仍排队。PR #12 与 PR #13 旧版工作流的 Ubuntu 检查通过、macOS 检查排队；两者的 strict freeze-readiness 按当前正式验收状态失败。PR #14 评审要求管理员核对实际 required checks。

GitHub classic branch protection 查询返回权限不足，ruleset 列表为空但不能据此确认实际 required checks。在仓库管理员确认普通 PR 的 required checks 与正式发布门禁前，不绕过旧的 strict 检查，也不合并到 main。能耗预算和正式 M0/M1 验收仍保持原状态。

## 2026-12-01 能量路由恢复点

最新产品主线已包含 PR #16 基础能耗及 PR #17 CI 分层；PR #18 设备休眠/唤醒等待集成，macOS job 需要确认最终重跑状态。分支保护状态无法通过当前 GitHub 权限读取，故未合并 PR #18。

活动工作树 `/workspace/uim-energy-experiment`，分支 `feature/s4-energy-aware-routing`。能量感知实验选择本机已收到的路径广告，按跳数、预计转发能耗、剩余能源、链路质量、在线/休眠/过期状态和滞回打分；Mesh 通过真实虚拟链路逐跳传送。4节点与100节点环 Demo 结果及测试日志见 `engineering/reports/product-mvp/s4-100network/RESULT.md`、`run4/`。最后一次运行：S3 Debug/ASan/UBSan 各2/2；S4 Debug/ASan/UBSan 各6/6；100节点实验重复运行一致。

100节点固定环、100条消息：基线交付12/100、能量拒绝88、能耗101,800 μJ；能量策略交付100/100、能耗752,900 μJ。按成功投递能耗约8,483 对7,529 μJ（约低11%），总能耗更高源于交付更多消息；不推断长期生存期。路径广告/向量由场景配置，未实现自主分布式发现或逐跳重新决策。休眠协调和多拓扑长期实验未完成。正式验收保持未通过。

首要工作：查询 PR #18 最新 macOS CI 和仓库必需检查；随后提交并推送当前实验分支。继续路线为分布式路由发现、网络级休眠协调、链/环/网格/随机固定种子长期实验。

## 2026-12-02 PR18 合并后的恢复点

最新远程主线为 `1cbe7899ccbf2bddd773248aca47ae8cc71319ac`（PR #18 已合入）。`feature/s4-energy-aware-routing` 已整合 PR #18 休眠与 PR #19 路由实现；联合用例覆盖睡眠下一跳故障、备用路径接管、唤醒后重发现并切回更短路径及确定性重放。Linux Debug、ASan（detect_leaks=1）、UBSan 的 S4 CTest 均 10/10，独立复核无阻断。提交 `e65c778` 已推送至 PR #19，GitHub Actions 正在运行；目前没有 GitHub 正式 Review 记录，且分支保护要求无法由当前账号读取。未启用 PR #19 自动合并。待检查 GitHub CI、正式 Review 与必需检查条件后再判断能否集成；之后依序更新 PR #20、#21、#22。PR #1/#6 仍开放且不属于该产品链，M0/M1 未验收。
