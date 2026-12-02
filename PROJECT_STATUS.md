# 项目状态

## 当前产品与集成状态（2026-12-02）

S1 单设备、S2 双设备、S3 十节点网络、100节点共网及基础能耗已完成。PR #18 设备休眠、PR #19 自主路由、PR #20 网络休眠协调及 PR #21 低功耗矩阵已合入 main。PR #21 merge SHA 为 `63929fe4993530b5dee926ed8d239435eceab114`。正式 S4/M0/M1 验收状态不变。

| 阶段 | 当前结果 |
|---|---|
| 单设备与双设备 | CLI 温度采样、能力发现、双设备自动发现及通信已在 main。 |
| 10 节点 | Mesh、多跳和离线恢复已在 main。 |
| 100 节点路由与能耗 | 自主路由、基础能耗和多拓扑仿真实验已实现；长期网络整体失效和分区仍未验收。 |
| 网络休眠协调 | PR #20 已合入。CI 产品批次、Linux、macOS、ASan、UBSan 全通过；短时备用路由场景不代表长期或并发休眠。 |
| 低功耗矩阵 | PR #21 已合入。覆盖链、环、网格、固定种子随机连通图和弦环，比较两种路由与休眠开关；100/250/500消息窗口可重复。矩阵不宣称普遍节能或整体网络寿命提升。 |
| 100 节点顺序休眠 | PR #22 目标已更新为 main；现有顺序休眠工作树已合入 PR #21 后的最新 main；独立复核确认休眠竞态逻辑保留，并补上节点2/75唤醒后的路径恢复断言。候选待提交推送及新基线 CI。旧头 CI 通过不代替新候选验证。 |

当前 PR #22 工作树 `/workspace/uim-sleep-rotation`，分支 `feature/s4-100node-sleep-rotation`。本地候选保留节点2和75先后休眠/唤醒及备用路径通信测试，已合并最新 main；独立复核无阻断，并增加唤醒后路由恢复断言。候选尚未提交、推送或构建。当前环境缺少 CMake，需以新提交的 GitHub CI 验证。PR #1/#6 保留开放，不纳入产品实验合并链。

主要未完成项为多节点并发/长期休眠、网络整体失效与分区统计、Core/HAL 内设备自治协议，以及正式 S4/M0/M1 验收。实验结果和口径见 `engineering/reports/product-mvp/s4-network-sleep/RESULT.md`、`engineering/reports/product-mvp/s4-low-power-matrix/RESULT.md` 和 `engineering/reports/product-mvp/s4-100network/`。

下一步：完成 PR #22 主线集成候选的独立评审，修复必要问题并推送现有分支，待新基线 CI 通过后按授权合入。随后确认 #18–#22 处理结果，再开展 MAEF 只读接入准备。

---

## 历史协作及状态记录
## 2026-11-29 MAEF 原生协作进度试用

本轮在独立分支进行 MAEF 文件协作/进度账本接入准备，首个集成提交 `095a3d5e41ac9c50fafc814bdd950bf4676ddf75`；账本 revision 2 于 `97a831a237065c31940e12684c38e8821ccd29ae` 关联该提交。MAEF `origin/main` `e08744d7d82b7ac58d60ac36cff3db7cae13dd60` 含 `progress` CLI 与只读恢复；项目级 Skill 和 `.maef/progress.json` 试用记录及验证证据见 `engineering/reports/MAEF_NATIVE_PROGRESS_TRIAL/README.md`。账本只记本次用户授权的接入变更，任务/测试集合为空；没有伪造获批任务。

MAEF Skill 文件来源摘要已核对；Codex CLI 实际 Skill 调用因模型请求超时未验证。MAEF `project-sidecar` 仅 plan-only，未应用框架锁/模板；项目引用受控更新缺口仍阻塞该部署路径。`engineering/framework.lock.yaml` 和 `engineering/maef_adapter.yaml` 保持原状态。M0/M1、规范、产品代码和验收结论均未改变；M0仍未正式验收，产品研发未获放行。

更新时间：2026-11-28（Asia/Shanghai，历史快照）。
当时记录为M0整改、manual_m0_only，正式M0验收BLOCKED，并写有“产品研发未开始”。该句已被后续 S1–S4 实际交付取代，仅保留为当时快照，不代表当前产品状态。
24项既有M0任务已细化交付及候选验收定义，权限扩展CR未批准。uint64候选Schema和数据驱动候选门禁8项测试通过；正式Schema/ABI/strict/CI不变。
真实MAEF 0.2.5已定位，离线框架49项及参考契约26项取得通过记录；构建来源为开发夹具，UIM尚未适配或签名授权。
Codex实际Skill读取、JSONL和结构化输出夹具完成；角色激活/恢复及UIM真实Runner闭环仍未验证。
15份完整规范仍缺失，80产品测试仍候选不可执行；A01至A10为P0且未正式关闭，A11延后产品阶段。
计划与恢复入口：engineering/M0_REMEDIATION_PLAN.md、engineering/reports/M0_REMEDIATION_STATUS.md、engineering/M0_ACTION_ITEMS.yaml和CR-M0-001至005。
未启动正式调度；本摘要不是MAEF状态数据库或验收receipt。

## 2026-12-01 能量感知路由实验进展

PR #16（基础能耗）和 PR #17（日常/正式 CI 分层及 S1 CLI 覆盖）已合入 main，对应主线 CI 通过。PR #18（设备休眠/唤醒）仍待集成；其余产品检查通过，但 macOS bootstrap 曾被取消并正在重跑。当前集成环境无法读取 GitHub 仓库分支保护配置，合并前仍需确认 required checks 和合并要求，因此未擅自合入 PR #18。

当前分支 `feature/s4-energy-aware-routing` 在 PR #16 能耗实现基础上增加实验级可配置 `EnergyRouter`、本地接收的路由广告、按路径逐跳 Mesh 传送、下一跳故障后的本地广告失效，以及 4 节点菱形和 100 节点环对照 Demo。4 节点场景中能量感知方案成功投递20/20，最短路径5/20；每成功投递能耗分别345与790 μJ（约下降56%）。100节点环的100条负载中，能量感知方案100/100，最短路径12/100；按成功投递能耗约7,529与8,483 μJ（约低11%）。因为能量方案成功传送更多消息，其总能耗更高（752,900 对 101,800 μJ），不能据此宣称总能耗或长期生存期改善。相同场景重放结果一致。

边界：路由广告和完整路径目前由实验场景夹具预置；本轮验证的是设备基于本地收到的广告选择端到端路径、虚拟 Mesh 实际逐跳转发，不是完整自主分布式路由发现或每个中继独立重选。只验证4节点菱形与100节点环的短负载，不代表长时间、多拓扑网络寿命结果。网络级休眠协调仍未实现。Debug/ASan/UBSan 本轮 S3 各2/2、S4 各6/6；详细日志和结构化输出见 `engineering/reports/product-mvp/s4-100network/run4/`。

正式 S4、M0/M1 状态不变。下一步完成 PR #18 的 macOS 检查及仓库合并要求核对，然后在本实验分支基础上继续分布式路由发现、网络休眠协调和多拓扑长期实验。
