# ChatGPT → Codex 正式交接（候选）
目标仓库 git@github.com:zwdjoin/uim.git，目标分支 main。此包未推送。

## 2026-12-02 当前交接：自主路由实验

当前 worktree：`/workspace/uim-energy-experiment`；分支 `feature/s4-energy-aware-routing`。PR #16、#17 已合入。PR #18 最新检查均通过且暂无评审，GitHub 当前报告可合并；仓库保护规则对当前账号不可读，故未合并。PR #19 已更新冷启动缓存增量，最新头提交的 Ubuntu、macOS、产品批次、ASan、UBSan 检查正在运行，暂无正式评审。PR #20、#21 开放，最近查询的 CI 均绿。

在 C++ Mesh 实验层实现按需 RREQ/RREP 路径向量发现、本地逐节点路由表、序列号/期限/跳数限制/重复抑制/双路径候选/切换滞回、失败后的自动发现和 50 ns 无路由请求退避；新增最短、能量、链路质量及组合策略。最新增量为冷启动时缓存首个未知路由业务包，发现完成后继续投递；每节点默认最多缓存16条，按路由租期过期，满队列和过期均有统计。100节点链形无需 Hello 或显式发现即完成99跳投递并确定性重放。Debug、ASan（泄漏检查开启）、UBSan 的冷启动路由专项各3/3，S3 Debug 2/2通过。详细结果见 `engineering/reports/product-mvp/s4-100network/run8/`。

本轮 Linux/GCC：S3 Debug 2/2；S4 的分布式路由、100节点 Demo 和公平策略对照 Debug、ASan、UBSan 各3/3。此前全套自主路由各9/9结果见 run7。路由表仍由 C++ Mesh 的设备模拟代理维护，C11 ABI v1 无网络收发入口；冷启动期间首个未知路由业务包可等待发现，故障后中继收到失败业务包仍不重放。随机拓扑长期耗尽实验未完成，休眠基础在 PR #20，多拓扑矩阵在 PR #21。正式 S4/M0/M1 状态不变。

下一步：跟进 PR #19 新头 CI 和独立评审；完成 PR #18 针对性评审及必需检查规则核对。真实 Core/HAL 自主路由需版本化网络收发接口，当前冻结 ABI 不包含该能力；尚未修改公共接口。随后继续多拓扑网络寿命及休眠协调实验。

## 2026-12-01 当前交接

### 当前 Git 与已交付功能

当前本地工作树：`/workspace/uim-sleep-wake`；分支：`feature/s4-sleep-wake-experiment`，以 PR #16 head 为基线。main 基线为 PR #15 合入后的 `7e121940ea6638999e59b11eb6285adf1f6e71f9`。PR #9–#15 已在 GitHub 合并；S1、S2、S3 与 100 节点网络都已进入主线。PR #16 的 Linux product-batch 和 sanitizer 检查通过，macOS bootstrap 排队；PR #17 的 GitHub Actions 全部通过。休眠/唤醒已推送为叠加 PR #18，CI 排队中，须待 PR #16 合并后才可并入 main。PR #1、#6 是较早的 M0 工程 PR，不包含当前产品实现。

### 本轮能耗实验

已在 S3/S4 实验层增加每个 Device Core 对应的能源账本；发送、接收、温度采样和转发事件按配置扣费；空闲和休眠用虚拟时间积分。默认能耗参数仅为仿真配置，不是硬件测量值。电量不足会拒绝该动作、保留未扣余额并增加 `drop_energy`/拒绝计数；节点可由显式虚拟事件进入休眠或唤醒，电量不足本身不会自动切换状态。C Core ABI、冻结 Schema、strict 与正式验收状态没有修改。

100 节点 Demo 本轮实测：99 跳消息投递和节点离线恢复保持成功；发送 447、接收 886、转发 244；能源合计初始 100,000,000 μJ、剩余 99,909,925 μJ，其中发送 44,700 μJ、接收 44,300 μJ、采样 75 μJ、空闲 1,000 μJ、低电量拒绝 0。节点 1 剩余 999,165 μJ。重放比较包含全部 100 个节点的账本。

验证记录：S1 CLI Debug 15/15；S2 Debug 1/1；能耗 PR 的 S3 Debug/ASan/UBSan 各 2/2、S4 各 3/3；叠加休眠分支 S3 各 2/2、S4 各 4/4。双设备睡眠期间拒收两次，唤醒后重新发现邻居并收取消息，休眠记账 10 μJ。测试均为本机 Linux/GCC/CMake 运行；详情见 S4 结果报告的 run2/run3。

能耗分支 PR #16 与休眠/唤醒叠加 PR #18 均已推送；#16 等待 macOS 检查，#18 的 CI 正在排队。PR #17 的 GitHub Actions 全部通过。MAEF 原生 Skill 已在当前会话加载使用。此次授权限于基础能耗及后续休眠唤醒实验，不代表能耗正式验收、完整 S4 或 M0/M1 通过。独立复审已完成；不在 PR #16 先合入前合并 #18，也未擅自合入 main。当前没有需要用户决定的事项。

---

以下为 2026-11-29 的历史交接；其中“产品研发未开始”“没有获批产品任务”等描述只反映当时时点，已被上方当前状态替代。

## 2026-11-29 当前交接：MAEF 文件协作与进度试用

上方“当前真实状态”保留其原记录时点，不覆盖为本轮审计事实。本轮从 UIM `main` 基线 `9266ea2805f37d75dccfd68f1e870183aa98f356` 创建独立分支 `integration/maef-native-progress-20261129`。MAEF 最新远端主线实测为 `e08744d7d82b7ac58d60ac36cff3db7cae13dd60`，已包含项目级进度账本 CLI、结构校验和只读 `recover`；版本 `0.1.0`，要求 Python `>=3.11`。

本轮实际变更和命令证据在 `engineering/reports/MAEF_NATIVE_PROGRESS_TRIAL/README.md`、`verification.json` 及同目录原始输出；项目级 MAEF Skill 副本位于 `.agents/skills/maef-native-development/`，7 个文件摘要与该 MAEF 提交一致。`.maef/progress.json` 只记录本次用户明确授权的接入变更，revision 2；`tasks` 与 `tests` 都为空，未把 `UIM-ENG-BOOT-005` 伪装成获批任务。恢复结果正确报告无活动任务/测试、`ready_to_resume=false`、阻塞和下一步。MAEF 账本不替代 UIM 正式任务状态、审批、租约或验收。

首个集成提交：`095a3d5e41ac9c50fafc814bdd950bf4676ddf75`。该提交后的独立 `recover` 已在报告中留证，退出码 1 来自账本明确的未解决阻塞，Git 工作区为空且账本摘要前后相同。

账本 revision 2 及其关联首个集成提交的元数据提交：`97a831a237065c31940e12684c38e8821ccd29ae`。它只更新 `.maef/progress.json`，不包含任务状态或测试结果。

Codex CLI 0.166.0 已发现 Skill 接口元数据，但模型请求连续超时，宿主是否实际加载/遵循仍 **NOT_VERIFIED**。系统默认 Python 3.9.6 不满足 MAEF `>=3.11`；本次 CLI 只安装在 `/private/tmp` 隔离环境，未配置 UIM 可移植运行时。项目 sidecar 部署只检查 plan，因 MAEF 缺少通用项目引用复核更新机制而未 apply；未创建 `.maef/framework.lock.json`、未改 UIM 正式 `engineering/framework.lock.yaml`。`engineering/maef_adapter.yaml` 仍 `unverified`。

没有获批可执行的既有 UIM 任务：现有 M0 任务仍为候选/阻塞状态。没有执行业务任务，也没有修改 M0/M1 状态、SPEC、业务代码或验收结论。下一步由维护者指定/批准一项现有 M0 任务及有效路径；之后才按原任务ID记录需求、依赖、路径、真实测试、证据和实现提交。project-sidecar 还须等待受控引用更新机制。接手后先核对 Git，再读取本节、试用报告和 `.maef/progress.json`，运行只读 `maef progress check` / `recover`；不得因本地账本恢复而认领任务。

## 历史真实状态（当时快照，已由后续产品交付更新）
原Bootstrap已存在；本包保留原工程任务、候选契约、测试向量及CI。没有新增UIM业务实现。完整原文0/15，正式冻结0/15；产品测试、MAEF及Codex本机能力尚未验证。历史原文片段独立保存，不能作为完整规范。

## 历史 M0 执行顺序（保留记录，不是当前产品任务）
1. 检查 FILE_MANIFEST.sha256 和本次迁移报告；阅读原文索引及阻塞清单。
2. 从原始对话导出或人工复制15份完整规范（包括版本和全部章节），保存独立历史版本，记录来源。使用 tools/bootstrap/stage_original.py 暂存并计算摘要；维护者核对完整性后通过正式变更审批导入规范路径，更新 source_manifest.yaml（FULL_ORIGINAL、批准、摘要），绝不自动批准。
3. 对照原文逐条核对需求、AC、INV、TC、任务及契约，补齐 source_traceability.csv 的条款定位和独立可执行测试。关闭冲突清单；任何缺失均阻塞对应冻结。
4. 实际验证 MAEF/Codex 版本及执行权限、租约、Worktree、恢复、证据接口。缺失通用功能回到MAEF，不在UIM重建。
5. 编译候选ABI、完善Schema、参考协议、状态机及黄金向量。维护者审批冻结，再启用正式任务调度。
6. M1–M5逐阶段验收；不得跳过M0或将参考向量通过视为产品通过。

## 历史接管提示词（保留原文，不是当前产品任务）
读取 CONTEXT.md、HANDOVER.md、AGENTS.md、START_CODEX.md、engineering/CONTEXT_OPEN_ISSUES.md 和真实Git状态。从最早可安全执行的M0任务开始，保留缺失标记；仅依实际代码及证据判定完成，不补造原文，不扩大业务，不绕过门禁。每阶段保存检查点，普通任务完成后由已验证的协调器继续调度。

## 2026-12-01 能量路由实验恢复点

当前开发工作树 `/workspace/uim-energy-experiment`，分支 `feature/s4-energy-aware-routing`。PR #16 能耗和 PR #17 CI 已合入 main；PR #18 睡眠/唤醒仍 open，macOS workflow 曾取消，最近一次重跑结果需从 GitHub Actions 确认。仓库分支保护 API 返回无权限，不能据此判断 required checks；合并前必须取得实际检查要求，当前未合并 PR #18。

路由实验实现位于 `experiments/mvp-s4/energy_router.{hpp,cpp}`，Mesh 本地广告与逐跳路径发送增量位于 `experiments/mvp-s3/mesh.{hpp,cpp}`。Demo/测试为 `energy_routing_demo.cpp`、`energy_routing_100_demo.cpp` 和 `tests/test_energy_routing.cpp`。本轮 Linux Debug/ASan/UBSan：S3 各2/2，S4 各6/6；S1 CLI Debug 15/15 和 S2 Debug 1/1 的既有验证未受此分支影响。重放及数值见 `engineering/reports/product-mvp/s4-100network/RESULT.md` 与 `run4/`。

重要限制：广告和完整路径由实验夹具预配，尚无自主分布式路由发现或中继节点按本地状态逐跳重选；100节点对照为固定环拓扑、每策略100条消息的短期实验，不是长时间多拓扑寿命研究。能量方案总能耗较高，因为成功交付的消息更多；每投递能耗在本场景约低11%。网络级休眠协调未实现，PR #18 仅承载设备休眠/唤醒基础实现且未合入。未修改冻结 ABI/Schema/strict；正式 S4/M0/M1 未验收。

下一步：确认 PR #18 macOS 重跑和保护规则；将路由实验保存到远端功能分支。随后实现自动分布式路由发现及网络休眠协调，再扩展链/环/网格/随机种子长期对照实验。

## 2026-12-02 PR18 集成后检查点

UIM `origin/main` 已推进到 `1cbe7899ccbf2bddd773248aca47ae8cc71319ac`（PR #18 合并）。当前工作树 `/workspace/uim-energy-experiment` / `feature/s4-energy-aware-routing` 正在更新 PR #19 到该基线；已保留自主路由和 PR #18 休眠实现，添加休眠下一跳失效、备用路径切换、唤醒邻居恢复及确定性重放联合测试。Linux GCC 14.2.0：S4 Debug 10/10、ASan（泄漏检查开启）10/10、UBSan 10/10 通过。该变更尚未提交或推送，待独立复审后更新 PR #19 并运行 GitHub CI。PR #20–#22 仍按依赖顺序处理；PR #1/#6 保留 open，未纳入产品实验链。正式 M0/M1 状态不变。
