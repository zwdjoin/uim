# 项目状态

## 2026-11-30 收敛第二轮与分层门禁提案

已核实MAEF PR12进入main，UIM PR7进入仍开放的PR6分支（c1f65da）；本轮建立独立后续分支，不重做旧提取。通用接口补资源预算/根目录拒绝和只读重算测试，薄适配补缺能力BLOCKED与接口回归；批准、strict及正式任务状态不变。精确实现与实际测试见本仓库convergence-002报告；分层CR保持PROPOSED，用户批准前不生效。

## 2026-11-30 工程职责收敛

本轮只提取通用候选证据校验与项目薄适配；产品契约/门禁及批准权留UIM，未更改正式任务或M0/M1状态。MAEF入口docs/research/CONVERGENCE-001.md；UIM入口engineering/reports/convergence-001/README.md。三层开工/验收条件是待批提案，strict继续失败关闭。准确SHA、测试和独评以专属报告为准；不复用旧聊天部署/通过结论。
## 2026-11-29 MAEF 原生协作进度试用

本轮在独立分支进行 MAEF 文件协作/进度账本接入准备，首个集成提交 `095a3d5e41ac9c50fafc814bdd950bf4676ddf75`；账本 revision 2 于 `97a831a237065c31940e12684c38e8821ccd29ae` 关联该提交。MAEF `origin/main` `e08744d7d82b7ac58d60ac36cff3db7cae13dd60` 含 `progress` CLI 与只读恢复；项目级 Skill 和 `.maef/progress.json` 试用记录及验证证据见 `engineering/reports/MAEF_NATIVE_PROGRESS_TRIAL/README.md`。账本只记本次用户授权的接入变更，任务/测试集合为空；没有伪造获批任务。

MAEF Skill 文件来源摘要已核对；Codex CLI 实际 Skill 调用因模型请求超时未验证。MAEF `project-sidecar` 仅 plan-only，未应用框架锁/模板；项目引用受控更新缺口仍阻塞该部署路径。`engineering/framework.lock.yaml` 和 `engineering/maef_adapter.yaml` 保持原状态。M0/M1、规范、产品代码和验收结论均未改变；M0仍未正式验收，产品研发未获放行。

更新时间：2026-11-28（Asia/Shanghai）。
当前为M0整改，manual_m0_only；正式M0验收BLOCKED，产品研发未开始。
24项既有M0任务已细化交付及候选验收定义，权限扩展CR未批准。uint64候选Schema和数据驱动候选门禁8项测试通过；正式Schema/ABI/strict/CI不变。
真实MAEF 0.2.5已定位，离线框架49项及参考契约26项取得通过记录；构建来源为开发夹具，UIM尚未适配或签名授权。
Codex实际Skill读取、JSONL和结构化输出夹具完成；角色激活/恢复及UIM真实Runner闭环仍未验证。
15份完整规范仍缺失，80产品测试仍候选不可执行；A01至A10为P0且未正式关闭，A11延后产品阶段。
计划与恢复入口：engineering/M0_REMEDIATION_PLAN.md、engineering/reports/M0_REMEDIATION_STATUS.md、engineering/M0_ACTION_ITEMS.yaml和CR-M0-001至005。
未启动正式调度；本摘要不是MAEF状态数据库或验收receipt。
