# 项目状态

## 当前产品状态（2026-12-02）

UIM 已完成 S1 单设备、S2 双设备、S3 十节点网络、100 节点共网与基础能耗。PR #18 休眠/唤醒和 PR #19 自主路由已合入 main（最新已知主线合并提交 `03dac350`）。网络协调休眠 PR #20 正在本地基线整合，尚未推送或合并。

| 阶段 | 当前结果 |
|---|---|
| 单设备 | S1 Core、虚拟运行时、能力发现、温度采样及 CLI Demo 已进入主线。 |
| 双设备 | S2 自动发现和消息通信已进入主线。 |
| 10 节点 | S3 Mesh、多跳及离线恢复已进入主线。 |
| 100 节点 | 100 个真实 C11 Core 实例共享虚拟 Mesh；自主路由发现已在 PR #19 验证链、环、10×10 网格等短场景。100 节点环可发现1跳与99跳路线并在断链后恢复。长期 A/C 寿命实验已在独立本地分支完成，结果见交接记录。 |
| 网络休眠 | PR #20 已有四节点环/链及100节点环备用路由接管测试；本地整合 PR #19 后新增“待路由发现样本阻止休眠”的竞态测试。最新候选 S3 Debug/ASan/UBSan 各 2/2，S4 各 11/11。独立复核发现的交互问题已修复，正在等待复核确认；整合候选尚未推送。尚未验证100节点长期或多节点并发休眠。 |

路由发现、选路和休眠协调仍由 C++ Mesh 仿真实验层维护，不在 C11 Device Core/HAL 中执行；冻结 ABI 未修改。PR #18 与 #19 已合入 main。PR #20 的协调休眠与 PR #19 新增的有限缓存行为已本地合并，尚待独立复核、推送后 CI。当前账号无法读取仓库分支保护设置；PR #19 按用户授权通过 GitHub 正常合并接口完成合入。

最新休眠协调分支本机验证：S3 Debug 2/2；S4 Debug、ASan（泄漏检测开启）、UBSan 各 11/11。对应场景和限制记录于 `engineering/reports/product-mvp/s4-network-sleep/RESULT.md`。另有 A/C 路由寿命实验，固定100节点环上最短路径首节点耗尽为48,503 ns、能量感知策略为65,502 ns；每成功消息能耗分别7,836与7,754 μJ。总能耗更高的一方也成功投递更多，不能据此称为总能耗下降。该结果和口径记录在独立分支 `feature/s4-routing-lifetime-experiment` 的 `engineering/reports/product-mvp/s4-100network/run8/RESULT.md`。

仍未完成：PR #20 远程集成、100节点长期休眠和四类路由/休眠组合对照、网格及固定种子随机拓扑长期实验，以及 Core/HAL 内设备网络协议。完整 S4、M0/M1 正式验收状态没有变化。

下一步：完成 PR #20 联合候选复核和远程 CI；满足仓库门禁后再处理 PR #21、#22。MAEF 接入准备仍按原计划等主线整理完成后再开始。恢复入口：`engineering/recovery/product-mvp/RESUME.md`。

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
