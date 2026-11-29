# ChatGPT → Codex 正式交接（候选）

## 2026-11-29 MAEF接管与UIM原生执行准备

本轮独立review-maef-m1-trial分支仅做M0检查、文件协作核对及执行方式提案；未改产品/公共契约/AGENTS/config/正式任务状态。入口engineering/reports/maef-m1-trial/takeover-20261129/HANDOVER.md。8项候选测试通过；正式M0 gate仍BLOCKED且formal_acceptance=false。CR-UIM-NATIVE-S1-001仅PROPOSED，未批准执行例外或S1范围。

此次正常更新根HANDOVER/PROJECT_STATUS属于项目自有记录维护，会使边车旧引用报告变化。没有手改锁或用升级采纳；真实审计及阻断输出另存。受控引用复核接口缺口在MAEF PR5记录，解决前暂停依赖旧引用的升级/resume。后续评审执行例外及S1准确版本，不能据文件接入启动产品开发。

目标仓库 git@github.com:zwdjoin/uim.git，目标分支 main。此包未推送。

## 当前真实状态
原Bootstrap已存在；本包保留原工程任务、候选契约、测试向量及CI。没有新增UIM业务实现。完整原文0/15，正式冻结0/15；产品测试、MAEF及Codex本机能力尚未验证。历史原文片段独立保存，不能作为完整规范。

## M0执行顺序
1. 检查 FILE_MANIFEST.sha256 和本次迁移报告；阅读原文索引及阻塞清单。
2. 从原始对话导出或人工复制15份完整规范（包括版本和全部章节），保存独立历史版本，记录来源。使用 tools/bootstrap/stage_original.py 暂存并计算摘要；维护者核对完整性后通过正式变更审批导入规范路径，更新 source_manifest.yaml（FULL_ORIGINAL、批准、摘要），绝不自动批准。
3. 对照原文逐条核对需求、AC、INV、TC、任务及契约，补齐 source_traceability.csv 的条款定位和独立可执行测试。关闭冲突清单；任何缺失均阻塞对应冻结。
4. 实际验证 MAEF/Codex 版本及执行权限、租约、Worktree、恢复、证据接口。缺失通用功能回到MAEF，不在UIM重建。
5. 编译候选ABI、完善Schema、参考协议、状态机及黄金向量。维护者审批冻结，再启用正式任务调度。
6. M1–M5逐阶段验收；不得跳过M0或将参考向量通过视为产品通过。

## 接管提示词
读取 CONTEXT.md、HANDOVER.md、AGENTS.md、START_CODEX.md、engineering/CONTEXT_OPEN_ISSUES.md 和真实Git状态。从最早可安全执行的M0任务开始，保留缺失标记；仅依实际代码及证据判定完成，不补造原文，不扩大业务，不绕过门禁。每阶段保存检查点，普通任务完成后由已验证的协调器继续调度。
