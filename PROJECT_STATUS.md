# 项目状态

## 当前产品与集成状态（2026-12-02）

S1 单设备、S2 双设备、S3 十节点网络及100节点共网/能耗实验已完成。PR #18 设备休眠、PR #19 自主路由和 PR #20 网络休眠协调已合入 main；PR #20 合并提交为 `f4947bb9d3d1bdaf69a74902830d986e8b2dec52`。正式 S4/M0/M1 验收状态仍未改变。

| 阶段 | 当前结果 |
|---|---|
| 单设备与双设备 | CLI 温度采样、能力发现、双设备自动发现及通信已在 main。 |
| 10 节点 | Mesh、多跳和离线恢复已在 main。 |
| 100 节点路由与能耗 | 自主路由、基础能耗和多拓扑实验数据已进入 main 或各自报告；具体长期寿命和网络整体失效仍未验收。 |
| 网络休眠协调 | PR #20 已进入 main。Linux、macOS、产品批次、ASan、UBSan 检查均通过；100节点环只覆盖单中继短时备用路由接管，不代表长期或并发休眠。 |
| 低功耗矩阵 | PR #21 已改为以 main 为基线。原分支有 Debug/ASan/UBSan、20组场景重放和长负载证据；当前本地已将最新 main 合入原 PR #21 工作树，解决 Mesh 统计字段冲突，候选尚未提交、构建或推送，等待独立复核。 |
| 100 节点顺序休眠 | PR #22 仍依赖 PR #21；待 PR #21 更新并集成后重新对齐基线、评审和验证。 |

当前低功耗矩阵工作树为 `/workspace/uim-low-power-matrix`，分支 `feature/s4-low-power-experiment-matrix`。该工作树合并最新 main 的结果尚未提交；本地执行环境当前缺少 CMake，因此需依赖 PR 更新后的 CI 完成最终构建验证。PR #21/22 仍需逐项检查；PR #1/#6 保留开放，不纳入产品实验合并链。MAEF 接入阶段尚未开始。

100节点矩阵包含链、环、10×10网格、固定种子随机连通图及弦环，比较最短/能量感知路由和休眠开关。数据是固定消息负载的可重复仿真，不证明一般节能或整体网络寿命提升；正式 S4/M0/M1 仍未验收。证据见 `engineering/reports/product-mvp/s4-low-power-matrix/RESULT.md`、`engineering/reports/product-mvp/s4-network-sleep/RESULT.md` 及 `engineering/reports/product-mvp/s4-100network/`。

下一步：独立复核 PR #21 最新 main 集成候选；在 CI 通过后推送并按门禁合入。随后更新 PR #22 基线、执行定向测试与评审。只有 PR #18–#22 处理完毕或明确记录暂缓原因后，才进入新版 MAEF 只读接入准备。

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
