# 项目状态

## 当前真实状态（2026-12-02，origin/main 7fa561e）

主线：origin/main = 7fa561e0949ec0b51ad876b51f999f9fafa264bb，由PR #26合入。PR #24同步MAEF Skill，PR #25实现百节点网络分区恢复实验，PR #26实现多桥冗余分区恢复实验；PR #18–#22的路由/能耗/休眠成果也已在主线。对应实验CI及提交记录以PR和报告为准。

另有本地工作树 /workspace/uim-pr24-verify，分支 feature/s4-redundant-partition-recovery，HEAD 1cab86d7b94872a91110cc1f6f8cdbca140f4336，比origin/main多4个提交，包含双桥场景和证据更新，尚未在主线。必须保留该工作树/分支；合并状态以GitHub PR查询为准。知识库工作应在单独分支进行。

|层次|当前状态|边界|
|---|---|---|
|仿真实验|S1 C11 Core/温度/CLI原型，S2双节点Mesh，S3多跳路由，S4能耗/休眠/路由/百节点分区/双桥恢复|可复用并作为实验回归；均不自动成为稳定产品需求完成|
|产品代码|实验目录外未发现完整稳定的Device Core/HAL/Provider/产品Network/Task Runtime或Studio；simulator/models/energy/ledger.*是C++能源模型组件|不得将experiments下原型称为已产品化|
|正式验收|M0历史结论M0_AUDITED_NOT_ACCEPTED；project为bootstrap_candidate，baseline approved=false，adapter unverified；M0/M1和正式S4未验收|80项registry REQ仍proposed；80个TC-CAND不可执行/NOT_RUN；M0/M1门禁保持原样|

规范与知识：engineering/source_manifest.yaml列出的15份规范均无完整且获批的原文，4份仅有片段。2026-12-02恢复包导入18份历史assistant草案/修订/重建稿并核对SHA；SPEC-001是重建候选，全部仍非批准规范。唯一明确的D1–D9方向确认见engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md，不包含80项REQ、量化AC或M0批准。详见根CONTEXT.md与engineering/knowledge/README.md。

GitHub当前PR #1和#6仍OPEN且mergeable=false。它们是旧MAEF隔离试用/M0候选工程，不是待集成的产品实验；未冻结契约和M0状态未改变。

下一条产品路线是先形成可追溯的源知识/需求基线，再按依赖产品化C11 Core、Provider/能力、Virtual HAL/Simulator、资源/能耗、消息/网络、安全任务与CLI/Studio。完整候选依赖见PRODUCT_ROADMAP.md。路线不批准新产品代码、不降低门禁、不自动拓展S4授权。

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
