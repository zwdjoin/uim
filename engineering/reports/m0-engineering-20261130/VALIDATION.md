# M0工程与契约本轮实际验证

准确源码/候选提交01bfb60e899bae9dfb65d54fe07415496a3ea416；只有后续报告提交另算Git HEAD。Python3.11，执行时PYTHONDONTWRITEBYTECODE=1。工具作者与独立评审均实跑14项M0单元测试，exit0；保留旧8项，没有删除或放宽原断言。

- tools/final-verification-01bfb60.json：命令、环境、准确SHA、退出码及full stdout/stderr。14项通过；真实候选gates默认、check_task CT002均BLOCKED/exit2/formal_acceptance=false。
- bootstrap-verification.json：现有validate/context均exit0，strict exit2；没有改默认strict或CI。
- candidate-check.json：14契约、24任务审计、15审批摘要、派生矩阵与canonical字段一致及保护路径不变。命令文本candidate-check-command.txt可重新运行。
- contracts/task_engineering_audit.json检查全部deliverables+required_artifacts，不只主产品文件；contracts/path_revision_proposal.json保留18个旧proposed仍漏的声明输出及逐项精确建议。正式任务和有效路径未改，建议不自动生效。
- INDEPENDENT_REVIEW.md：独立/root/m0_independent_review按准确提交复审，无阻断候选交付问题。初次评审额度失败不算评审；恢复后实际读取、测试及最终复核。

真实修订：CT003/004/005把新增所有权/操作ID设计混列既有事实，已拆分并补S1局部来源；工具把JSON按YAML放宽解析，独立探针确认后修复严格JSON、重复键和非JSON常量拒绝。tools/pre-fix-json-probe.json与前后日志保留。结构/合成测试不是产品契约行为验收，14产品契约测试仍NOT_RUN。

本批未改S1产品、公共Schema/ABI、正式任务、源规范、基线/框架锁/adapter、根AGENTS/config、正式mandatory列表及验收权威。所有新契约UNFROZEN、批准null，不签ACCEPTED，不关闭M0-A01至A10。历史报告原样保留。
