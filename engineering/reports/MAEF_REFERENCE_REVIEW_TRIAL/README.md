# UIM MAEF引用复核隔离试用

基线43d6b5f：此前仅plan-only，未部署框架锁或模板。当前用户授权仅独立模板、框架锁、部署元数据、必要互斥及本目录。产品、任务、状态、规范及现有入口配置保持原样。

UIM根AGENTS允许M0工具验证，adapter fallback为manual_m0_only。本次不是正式任务领取，未制造lease/fencing。

固定引用表没有本试用报告，但包含.maef/HANDOVER.md。本次依据用户允许的单独列明例外，将新增.maef/HANDOVER.md明确纳入隔离工具试用写集：首次部署时保持ABSENT，随后创建真实试用交接文档，演示audit→显式复核→audit。不调用存在双写中断缺口的旧handover create；不改根HANDOVER.md。该文件仅协调记录，不构成正式任务或验收状态。

等待MAEF固定提交本地验收后生成新的sidecar计划，旧绝对路径计划不可复用。

允许写集：.maef/templates/{HANDOVER,STATUS,TASK,WORKLOG}.md、.maef/framework.lock.json、.maef/deployments/**、必要互斥文件、单独列明的.maef/HANDOVER.md及engineering/reports/MAEF_REFERENCE_REVIEW_TRIAL/**。任何其他路径变化均阻断。

## 本轮实际结果
固定MAEF实现b95ce195d727c62048911727793842c11ea127fd，从git archive独立源码执行。新sidecar计划只有五项create及三项guard_absent（后者不写入）；显式apply成功。随后按前述单列写集新增真实.maef/HANDOVER.md，audit发现引用变化；只读reference-review计划绑定HEAD、锁前态、精确路径、前后摘要与复核证据；显式apply后audit CLEAN。未调用旧handover create。

project-owned-before-after.json逐项核对所有既有tracked文件字节摘要、mode、mtime_ns均不变。脚本首次将guard_absent误当写项而断言停止，当时尚未apply；核对计划后仅将create作为写集，保留guard_absent约束继续。没有放宽产品检查。

A：MAEF本地专项及回归由MAEF PR交付，本UIM实际首次部署和引用复核闭环通过。
B：四模板、专用锁及操作日志已仅在此隔离worktree落盘，交接.maef/HANDOVER.md单独列明；原工作区无部署。
C：宿主实际加载NOT_VERIFIED；scheduler/lease/fencing/runner未接入，未制造令牌。
D：本轮结构/context检查exit0、M0 unittest8项通过；strict exit2仍阻塞15/15原文缺失或未批准及产品验收，M0/M1状态与业务结论不变。

恢复入口：先核对Git实际HEAD，再读本报告及MAEF部署/引用复核契约。报告命令记录含退出码和固定输入路径；未知操作先对账，不盲目重放。计划绑定当前独立worktree路径，不可在main直接重用；本PR不应据此宣称main已部署或批准产品开发。不自动合并。
