# M0工程与契约对账

已补齐14份计划中原缺失的候选交付物，未批准或替换公共契约。task_engineering_audit.json逐项列24项原任务输出、现有路径、候选路径、文件存在性和验收命令。文件存在不等权限生效或验收通过。原CR-M0-001至005保持待批，M0-A01至A10不正式关闭。CT002采用已有uint64候选而非重复造Schema；C标量不携带clock/domain/epoch，提出显式转换上下文和拒绝错域方案，未伪造数值错误码或完整原文。

## 新发现：证据输出路径遗漏

逐项核对deliverables与required_artifacts并集发现，现有CR-M0-002建议路径仍遗漏部分工程证据输出（例如CT-001.evidence.json）。task_engineering_audit.json分别报告effective/proposed覆盖；path_revision_proposal.json提出逐任务精确路径，不以整个engineering/**扩权代替最小变更。原正式任务、有效权限和旧CR保持原样，须修订路径提案并获批后才可正式执行。
