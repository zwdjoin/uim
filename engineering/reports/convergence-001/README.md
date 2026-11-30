# 工程工具收敛与三层开工提案

基线PR6 ca23a05ad64f5ed77f922bb5590cb77311715f76，本分支堆叠PR6，不将14份候选契约或18路径建议视作已批准。产品代码/规范/任务/工程锁/adapter/AGENTS/config及strict、gate_policy不变。

将tools/m0/gates.py的通用evaluate/result/confined/text委派给MAEF candidate_evidence。项目策略、JSON/YAML加载、check_task及exit2保持。缺少MAEF能力时返回BLOCKED，不自动安装，不回退复制实现；显式使用固定MAEF提交的独立环境。迁移映射/完整方案见MAEF docs/research/CONVERGENCE-001.md。这里是兼容工具试验，不升级engineering/framework.lock或maef_adapter，不认证审批。

A工程前置：范围/权限/独立worktree/测试入口/准确证据/独评/恢复；B下一批直接产品依赖：版本和摘要批准及可执行验收；C完整M0/M1：原strict/mandatory/release全部保留。三层只是待批调整建议，不生效。sources与baseline按B/C，task_definitions按A，executable_acceptance按A/B/C拆分，maef/runner/framework_e2e需现行例外或正式适配，independent_review每批保持；close_M0-A01～A10及G0～G11不关闭。

freeze-readiness真实原因不是缺框架模板：15/15原文缺失或未批准、候选业务测试未实现/执行及MAEF/Codex未正式验收；gate_evidence还绑定旧候选SHA且gates/release_gates为空。14候选均UNFROZEN/approval=null；24任务存在不等验收；18路径建议不等权限。

已批S1组件不等全S1：ROOT_REVIEW绑定7b44b24及局部批准来源，实际C11 Core、C++ SIM与组件测试在experiments/mvp-s1，历史三配置各11/11。CLI TC01/11/12/14与JSON依赖尚未批准/验证。下一批优先组件证据与恢复核对、明确CLI依赖决定；公共契约优先CT001–005逐项审批，不扩大产品范围。

本轮测试与准确MAEF实现SHA见verification.json；独评见REVIEW.md。交接先核对Git、该报告、PR6契约矩阵和S1 APPROVAL_RECORD，再运行原tools/m0/gates.py及strict；失败保持BLOCKED。回滚本PR工具委派可恢复PR6，不涉及数据库、锁或业务数据迁移。

固定MAEF实现：971ae60dcfec44ab1e8d566213fd8b7407c386d2。兼容测试命令的PYTHONPATH仅用于隔离试用，不变更项目正式锁。可复现方式：将该提交checkout到独立目录，在独立Python>=3.11环境安装该目录及UIM现有测试依赖，再以同一环境执行tools/m0/gates.py。verification.json记录实际路径和解释器；不是产品已升级声明。MAEF后续文档提交不改变该实现文件。
