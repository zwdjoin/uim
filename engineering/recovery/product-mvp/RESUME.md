## 2026-12-02 多桥冗余分区实验恢复点

- 本批使用已批准的 S4 阶段授权。实现分支以 PR #25 的已合入结果为依赖。远端 main 已到 `6c09358aff9cf31634c592d61a61e2e14db6ce04`；`feature/s4-redundant-partition-recovery` 已从 PR #25 独立提交 `df3d443` 衍生并 rebase 到该 main。PR #25 的改动只保留在主线共同基线，没有重新引入。授权记录见 `AUTHORIZATION.json`，正式 revision/lease/fencing 未使用。
- 依赖仍为现有 S4 Mesh、Device Core 与能源账本。具体写集为 `experiments/mvp-s4/partition_recovery.cpp`、`experiments/mvp-s4/tests/CMakeLists.txt`、`AUTHORIZATION.json`、本恢复文件和同一低功耗报告目录下的多桥结果。实验在既有双环加 45–56 备桥上先切断直接边 50–51，验证两向在备桥上继续送达；再切断 45–56，验证分区探针过期且两区内部消息送达；恢复备桥后再验证自治重新发现与双向恢复。结果 JSON 同时记录每阶段的收件箱消息、控制 TX/RX、路由更新、容量/链路丢弃和能源分项。原场景单桥模式的输出与 PR #25 基线逐字节相同。
- 本轮通过了初步 Debug 场景并按验证结果调整探针时序和桥路断开顺序。完整 Debug/ASan/UBSan 回归、最终代码独立评审、最终基线 SHA 及远程 PR/CI 状态等待收尾更新。完成后在此追加确定结果和 PR 编号。
- 之前阶段提案已获维护者“批准”，当前授权适用于普通 S4 实验批次至 `2026-12-08T00:03:02.458620Z`，不自动覆盖超出记录路径、正式验收、ABI/Schema 变更、合并或发布。

## 2026-12-02 百节点分区与恢复实验（Asia/Shanghai）

- 本批次经维护者在接管会话明确批准，可开发、测试、独评、提交、推送功能分支并创建 PR。基线为 `origin/main@87b654a1ec80b97fecd9fd326d698b9fc73454d0`；`feature/s4-network-partition-recovery` 在 `/workspace/uim-pr24-verify` 复用恢复检查点 `8e37ed8`。MAEF 固定上游为 `b792abf3ea9776a1f538bf44931ba81af47775e2`。
- 本批直接依赖为基线中的 `experiments/mvp-s3/mesh.{hpp,cpp}`、S1 Device Core/Runtime、`simulator/models/energy/ledger.{hpp,cpp}` 及 S4 CMake/CTest。独立开工评审确认单桥双环、路由租期、收件箱计时和物理账本口径可用。写路径仅为 `experiments/mvp-s4/{partition_recovery.cpp,CMakeLists.txt,tests/CMakeLists.txt}`、本恢复文件及既有低功耗报告目录内的 `partition-recovery.json` 和 `partition-recovery-ctest.log`。构建输出在 `/tmp/uim-product-partition/{debug,asan,ubsan}`。实验批次使用原生 Codex 协作，无正式 revision、lease、fencing 或阶段验收结论。
- 100 个独立 Core 分布在两个 50 节点环，50–51 是唯一跨区边。断链前 4/4 送达。断链后两次既有跨区路由均遇到链路丢弃，后续新发的两个跨区样本均等到过期，两个区内探针均送达。分区期间显式安排冗余节点 49 休眠和唤醒，账本记录 1 μJ 休眠能耗。链路恢复后两个新样本均触发自治路由重新发现并在 18 ns 后送达。恢复时间从物理边恢复事件计至收件箱首次出现对应消息，以 1 ns 步长观测。记录分阶段实际投递、路由控制收发、容量与链路丢弃，以及能源账本各项差额。路由容量累计在连通和恢复阶段各有 4 次丢弃，实验中的待路由样本无容量溢出。结果限于本固定拓扑与探针时序。

- Linux/GCC Debug 全量 18/18，ASan（含泄漏检查）及 UBSan 新场景各 1/1。三种构建输出的 JSON 字节一致，每次运行内部也比较两次独立场景。开发后由独立 Codex Agent 复核代码并运行 Debug 实验，无阻断。证据见 [实验结果](../../reports/product-mvp/s4-low-power-matrix/partition-recovery.json) 和 [CTest 日志及代码摘要](../../reports/product-mvp/s4-low-power-matrix/partition-recovery-ctest.log)。
- 恢复时以功能分支最新提交和对应 PR 为准，查询 `gh pr view feature/s4-network-partition-recovery -R zwdjoin/uim`。本分支包含 PR #24 原未推送恢复检查点。后续可扩展多桥冗余和多次分区，但需有效授权后开工。

### 阶段授权调整提案（待维护者决定）

仅补充 CR-M0-006 L-A 的授权来源及有效期条款，并在现有 `AUTHORIZATION.json` 记录维护者的阶段决定。拟允许维护者明确批准一次 S4 实验阶段，覆盖 `experiments/mvp-s4/**`、`experiments/mvp-s3/mesh.{hpp,cpp}` 中已有仿真实验接口内的普通功能、回归修复及必要测试，以及现有 `engineering/recovery/product-mvp/**`、`engineering/reports/product-mvp/**` 内直接相关记录。建议授权至 2026-12-08 00:03:02 UTC，或维护者撤销、S4 实验转入正式验收，以先到者为准。各批继续绑定基线 SHA、明确逐文件范围、直接依赖、验收、独立评审和隔离分支，再按阶段授权本地提交、推送功能分支、发起 PR。PR 交付结束该批次，阶段授权可用于后续范围内批次。L-B、L-C、正式凭据、冻结接口、公共 Schema、发布和合并规则继续按现行条款执行。超出列举范围的变更仍需单独批准。本提案未生效。

## 2026-12-02 接管检查点（Asia/Shanghai）

- 仓库 `zwdjoin/uim`，远端 main / PR #24 合并提交 `87b654a1ec80b97fecd9fd326d698b9fc73454d0`。原工作树 `/workspace/uim` 的 `work` 停在 `6172760be43d577cd8d7d1545d89020cb97b3dd2`，干净且已在 main 历史中。验证工作树 `/workspace/uim-pr24-verify` 从 PR #24 精确提交检出，随后建本地恢复分支。
- 宿主目录已发现云端 MAEF Skill，本会话实际读取并应用。另行读取 UIM 项目副本，核对同步记录中的 6 个 Skill 文件和固定上游 `b792abf3ea9776a1f538bf44931ba81af47775e2` 的 56 个运行时文件，全部匹配各自摘要。项目副本是否由宿主自动加载未获证实。
- 固定版本运行 `python -m maef progress recover --project <worktree> --remote`。旧账本 revision 2 返回 `NEEDS_REVALIDATION`，未登记任务与测试。Git 和实时 PR 查询确认 S1–S4 已交付实验在 main，未见待集成的产品 PR。旧 A/C 寿命实验已随矩阵进入主线，无需重做。PR #1、#6 仍开放，沿用既有 M0 阻塞记录；当前保护接口 HTTP 403，合并要求无法完整核实。
- PR #24 精确提交的本地 S4 Debug 完整 CTest 17/17 通过，覆盖 100 节点路由、寿命对照、轮换休眠和低功耗矩阵。原始结果见 [CTest 日志](../../reports/product-mvp/s4-low-power-matrix/pr24-s4-debug-ctest.log)。复跑命令为 `cmake -S experiments/mvp-s4 -B /tmp/uim-product-pr24/debug -DCMAKE_BUILD_TYPE=Debug`、`cmake --build /tmp/uim-product-pr24/debug -j 4`、`ctest --test-dir /tmp/uim-product-pr24/debug --output-on-failure -j 3`。
- 下一就绪候选为百节点分区恢复实验。仅复用 `Mesh` 现有链路事件与自治路由接口，在 S4 实验目录新建场景入口并接入 CTest。固定等规模两区及单跨区边，分别检查断链前跨区成功、断链期间区内仍可投递且跨区无投递、恢复后自主发现并成功投递、同一输入重放一致。按实际投递记录验收，保持公共契约与正式任务状态。开工前需明确批准这一批次，再按 CR-M0-006 L-A/L-B 绑定精确输入、写路径、测试和独立评审。此前批次交付已结束其授权，旧账本不能用于认领。没有正式调度令牌或阶段验收变更。

## 2026-12-02 100节点轮换休眠检查点

最新工作树 `/workspace/uim-sleep-rotation`，分支 `feature/s4-100node-sleep-rotation`，基于 PR #21。只新增 `test_network_sleep_coordination.cpp` 中的100节点冗余环轮换休眠验证，及 `engineering/reports/product-mvp/s4-low-power-matrix/RESULT.md` 和 `relay-rotation/` 证据。节点2、75先后休眠/唤醒，路径绕行后消息投递成功，重放一致；Debug、ASan（泄漏检查开启）、UBSan 各1/1。独立评审无阻断。已推送为 PR #22，CI 全绿，尚无评审；PR #21 基础分支开放且 CI 全绿，未合并 main。

## 2026-12-02 自主分布式路由检查点

活动 worktree `/workspace/uim-energy-experiment`，分支 `feature/s4-energy-aware-routing`。PR #16/#17 已合入；PR #18 当前头提交 CI 全绿但 open、未评审、合并状态不稳定。当前无法读取 GitHub 分支保护要求，未合并 PR #18。自主路由 PR #19 最新提交的 Linux/macOS CI 均通过，合并状态 clean，但仍无评审、未合并。

新增实验在 `experiments/mvp-s3/mesh.{hpp,cpp}`，100 节点演示/策略对照在 `experiments/mvp-s4/{autonomous_routing_demo.cpp,distributed_routing_comparison_demo.cpp}`，测试在 `experiments/mvp-s4/tests/test_distributed_routing.cpp`。路由使用按需路径向量 RREQ/RREP，无预置完整路径；每个模拟节点在 C++ Mesh 持有局部表。100 节点链形 99 跳成功，发现更新99条、路由控制 TX/RX 各198、确定性重放一致；100 节点环发现1跳和99跳路径，关闭直连后经99跳路径恢复；10×10网格发现并投递18跳路由。四节点冗余环故障恢复测试也通过；首个故障业务包丢弃，后续成功。

策略包含最短、能量、链路质量和能量+质量。低电量中继环形对照：最短投递11/100、能耗123,850 μJ、单位成功11,259 μJ；能量感知投递100/100、能耗782,400 μJ、单位成功7,824 μJ。更高总能耗来自更多成功消息；匹配高能量条件下策略相同（两者100/100、782,400 μJ）。详见 `engineering/reports/product-mvp/s4-100network/RESULT.md`、`run7/`。

最终本机 Linux/GCC Debug/ASan（泄漏检查开启）/UBSan：S3 各2/2，S4 各9/9；`git diff --check` 清洁。评审没有发现路由逻辑阻断，边界建议已补测。路由仍不在 C11 Core/HAL 中；随机拓扑长期耗尽和网络级休眠协调尚未完成；正式 S4/M0/M1 未验收。PR #19 已更新并通过 CI；下一步跟进评审，继续不改变冻结 ABI 的 Core/HAL 本地协议方案，再实现随机多拓扑长期实验和休眠协调。

## 当前检查点（2026-12-01）

最新已核对主线是 PR #15 集成后的 `main`，提交 `7e121940ea6638999e59b11eb6285adf1f6e71f9`。PR #9–#15 已合并。S1 单设备 CLI、S2 双设备通信、S3 十节点组网、S4 百节点共网和路由恢复均已进入 main；不应按下方历史交接重复判断为未实现。

当前本地 worktree：`/workspace/uim-energy-experiment`，分支 `feature/s4-energy-experiment`，基于上述 main。能耗实验已提交并推送，PR #16 已创建；GitHub Actions 正在运行。

本轮在 Simulator Mesh/S4 实验层添加每设备独立能源账本及可配置的初始能量、TX/RX/采样费用、idle/sleep 功率；使用虚拟纳秒作确定性积分，分别保留 idle/sleep 的余数。Mesh 实际采样、Hello/数据发送、转发和接收事件会记账。余额不足时拒绝本次动作，不扣未完成动作费用，增加 `drop_energy` 和账本拒绝计数；设备不会自动休眠或离线。功率上限为 1 W，所有值是实验参数，不是硬件标定值。Core ABI、冻结 Schema、strict 和正式验收文件均未改。

本轮运行结果：100 个真实 Device Core 同一 Mesh，99 跳消息成功，节点离线后恢复并重新送达；通信统计 tx=447、rx=886、forwarded=244。全网初始/剩余能量为 100,000,000/99,909,925 μJ，TX/RX/sample/idle 分别消耗 44,700/44,300/75/1,000 μJ，sleep=0、能量拒绝=0；节点 1 剩余 999,165 μJ。重复运行比较全部 100 个节点的账本及全网总计，结果一致。

本机 Linux/GCC 测试：S1 CLI Debug 15/15；S2 Debug 1/1；S3 Debug、ASan、UBSan 各 2/2；S4 Debug、ASan、UBSan 各 3/3。报告补充及演示输出在 `engineering/reports/product-mvp/s4-100network/RESULT.md` 和 `run2/`。独立代码审查没有发现阻断项；已补多节点初始电量总和溢出测试。

正式 M0/M1 和完整 S4 仍未验收。能耗实现只有本地产品实验授权，不表示正式能源任务状态或验收结论改变。下一步检查最终差异、重跑最终验证并交付能耗 PR；S1 CLI 日常 CI 覆盖如实施则单独建分支/PR，避免与产品实现混合。之后优先推进休眠/唤醒和低功耗邻居发现。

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

## 2026-12-02 休眠协调恢复点

从 `/workspace/uim-network-sleep` 的 `feature/s4-network-sleep-coordination` 继续。该分支基于 PR #19 自主路由功能，带入 PR #18 设备休眠/唤醒基础代码；协调休眠已提交并推送，PR #20 已创建，CI 已全部通过，当前等待正式评审。新增代码评审通过，最新 Linux S4 Debug/ASan/UBSan 各11/11，S3 Debug 2/2。100节点环单节点休眠/备用路由接管测试已加入，并在 Debug、ASan、UBSan 各11/11通过。详细场景/限制见 `engineering/reports/product-mvp/s4-network-sleep/RESULT.md`。

同一个开发周期另有 `/workspace/uim-routing-lifetime-experiment` 的 A/C 寿命实验分支 `feature/s4-routing-lifetime-experiment`，本地提交 `8b5e137`，未推送。其报告位于 `engineering/reports/product-mvp/s4-100network/run8/RESULT.md`；独立复核未发现计算和实验设计阻断；正在补充发现完成时逐设备余额对照和等量投递比较，避免过度解读约1%的单位消息能耗差异。它不能被当成 B/D、网格/随机拓扑或休眠寿命结果。

PR #18、#19 都仍未合入；此前 GitHub 检查显示两者 CI 通过且无已提交评审，但账号无法读取 main 分支保护规则。不要绕过 required checks 或自行合入 main。路由、睡眠和寿命实验均在 C++ Mesh 实验层，未进入 C11 Core/HAL；正式 S4/M0/M1 状态不变。当前下一步为处理最终复核、提交隔离功能 PR，并开发100节点休眠协调和四种策略长期对照。
## 2026-12-02 当前低功耗实验检查点

活动 worktree `/workspace/uim-low-power-matrix`，分支 `feature/s4-low-power-experiment-matrix`。该分支基于 `/workspace/uim-network-sleep` 的 PR #20，并包含 `/workspace/uim-routing-lifetime-experiment` 的 A/C 寿命对照。不要把 PR #18/#19/#20 当作已合入；CI 全绿但仍待评审，分支保护不可见且没有合并 main。

新增 100 节点矩阵程序覆盖链、环、10×10 网格、固定种子随机连通和冗余弦环；最短/能量感知策略与休眠开关形成20组，每组确定性重放。CLI 默认100条，支持 `--messages N`。路由准备、休眠协调、负载及故障恢复的能耗/控制统计口径分开，记录容量丢弃；只在仍有电且未休眠的已学习路由中继上注入离线。另完成250条固定负载延长实验。

结果和口径：`engineering/reports/product-mvp/s4-low-power-matrix/RESULT.md`；结构化数据：同目录 `low_power_matrix.json` 与 `long_run_250.json`。环形250条对照中，能量感知比最短路径多交付33条，首节点耗尽观测延后约33%，但总能耗更高（1,068,700 对824,600 μJ），不能称为节能。仍未完成整体网络失效、多节点轮换休眠和全局分区测量；正式 S4/M0/M1 状态不变。

最终状态：默认100条矩阵及4项参数拒绝测试，Debug、ASan（detect_leaks=1）、UBSan（halt_on_error=1）各5/5通过；三种构建的20组 payload 逐字一致。分布式路由测试 Debug 2/2、ASan/UBSan 各1/1通过。250条扩展矩阵在 Release 完成，逐组重放一致。独立复核无剩余阻断，`git diff --check` 清洁。功能已推送为 PR #21，以 PR #20 分支为基线；最新提交的 GitHub CI 运行中，暂无评审，未合并。产品路由和休眠仍在 C++ Mesh 仿真层，没有修改冻结 C ABI/Schema。


## 2026-12-02 500 条负载及 PR 更新

Release 500 条/拓扑矩阵证据保存在 `engineering/reports/product-mvp/s4-low-power-matrix/long_run_500.json`，SHA-256 `f36635541695c63f9b254a8d9aa71c1b19ac57f98ea330eb7092ea3fd1db1a36`。逐场景内部双跑及 CLI 独立整包重跑均一致；20组没有容量丢弃。结果表和限制已加到 `RESULT.md`。这只是固定消息负载，不含全网分区/整体失效测量。

PR #18、#19、#21、#22 检查均通过；PR #18 macOS 已通过。PR #21 与 #22 仍 OPEN，#22 以 #21 为基线。均未见正式评审结论。分支保护仍不可读取，未合并。PR #20 也仍未合入。


## 2026-12-02 PR #20 已合入；PR #21 已通过新基线验证

PR #18、#19、#20 已合入 main；PR #20 merge SHA `f4947bb9d3d1bdaf69a74902830d986e8b2dec52`。PR #21 目标为 main，当前提交 `df6d556119f8ae20618c4b1048f0ae9b97761c95` 已推送，GitHub 产品批次、Ubuntu、macOS、ASan、UBSan 全部通过；独立复核无阻断。首次集成 CI 抓到的严格缩进告警已修复。矩阵重放比较已包含 `delivered_hop_count` 和休眠计数；该 hop 指标只统计自主路由投递。

当前工作树 `/workspace/uim-low-power-matrix`，分支 `feature/s4-low-power-experiment-matrix`。PR #22 仍依赖 #21，头为 `c335b13197f76de8d8800696047f5a24770eb514`，需在 #21 合入后更新目标并执行新基线评审和 CI。PR #1/#6 保持开放候选，正式 S4/M0/M1 与 MAEF 状态不变。


## 2026-12-02 PR #21 已合入；PR #22 基线更新中

PR #18–#21 已合入 main；PR #21 merge SHA `63929fe4993530b5dee926ed8d239435eceab114`。PR #22（`feature/s4-100node-sleep-rotation`，旧头 `c335b13197f76de8d8800696047f5a24770eb514`）已改为以 main 为目标。现有 worktree `/workspace/uim-sleep-rotation` 已合并最新 `origin/main`；自动合并唯一文本冲突在 `PROJECT_STATUS.md`，已重写当前状态并保留主线历史区。独立复核确认 PR #20/#21 交互保持，且节点2/75唤醒后的路由恢复断言正确。新基线候选尚未提交/推送/构建；本环境缺少 CMake，旧头的 Debug/ASan/UBSan 通过证据不能替代新 CI。

下一步提交并推送原分支，待新 CI 通过后按用户授权合入。PR #1/#6 保留开放；正式 S4/M0/M1 不变；MAEF 更新尚未开始。


## 2026-12-02 PR #18–#22 产品集成完成

远程 main 当前为 `1f8970807d5c360904b317e2a553bc3bb5b312aa`。PR #18–#22 已按依赖顺序全部合入，最后的 #22 在100节点环验证节点2/75依次休眠、替代路由送达及唤醒后的路径恢复。PR #20–#22 最终基线 GitHub 产品批次、Ubuntu、macOS、ASan、UBSan 全通过；所有本地 worktree 均干净。

PR #1/#6 仍开放，原因是与当前 main 冲突、freeze-readiness 失败、无独立评审；#1 的 M0/BOOT-001 仍未完成，#6 是未冻结候选契约。不得记为批准或关闭。正式 S4/M0/M1 验收状态不变。

下一项按授权为新版 MAEF 的只读兼容性接入；不得替代 UIM 正式任务、授权和验收体系。
