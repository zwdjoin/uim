# 项目状态

## 当前产品状态（2026-12-01）

UIM 已进入单设备能力验证之后的多设备网络实验阶段，产品研发不是“未开始”。当前 `main` 位于 S4 100 节点 Mesh 网络实验集成之后；S1 CLI、S2 双设备通信、S3 10 节点多跳及 S4 100 节点网络均已进入主线。PR #9–#15 已合并；PR #15 后的日常 CI 结果在此前交付中已全部通过。

本地能耗实验分支 `feature/s4-energy-experiment` 基于当前 `main`，已提交并推送；能耗 PR #16 已创建，GitHub Actions 正在运行。本轮新增实验层每设备能源账本、可配置发送/接收/采样及空闲/休眠能耗、虚拟时间积分、低电量拒绝行为、100 节点每设备与全网统计及确定性比较。

| 阶段 | 当前结果 |
|---|---|
| 单设备 | S1 Core、虚拟运行时、能力发现、温度采样和 CLI Demo 已集成；本机 Debug 15/15 通过。 |
| 双设备 | S2 自动发现和消息通信已集成；本机 Debug 1/1 通过。 |
| 10 节点 | S3 Mesh、多跳及离线恢复已集成；本机 Debug、ASan、UBSan 各 2/2 通过。 |
| 100 节点 | S4 100 个 Core 共网、99 跳传送和离线恢复已集成；本轮能耗实验 Debug、ASan、UBSan 各 3/3 通过，统计重放一致。 |

本轮能耗结果使用实验配置值，不代表真实无线芯片测量或能源预算模型。休眠功耗已纳入能源账本并单测，但网络场景尚未加入设备休眠/唤醒行为。正式 M0/M1 和完整 S4 验收仍未通过；本轮没有修改 strict、正式 Schema/ABI 或验收状态。

下一项：审阅并交付此能耗实验分支；随后在有效授权内推进设备休眠/唤醒和低功耗邻居发现。恢复入口：`engineering/recovery/product-mvp/RESUME.md`。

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
