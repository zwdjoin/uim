# M0 接管核验检查点

日期：2026-11-28（Asia/Shanghai）。
被核验集成提交：3306792cd53b75cdcede14834cd082732058d8b2（已验证 origin/main 指向此提交）。
已读取 CONTEXT.md、HANDOVER.md、AGENTS.md、PROJECT_STATUS.md、基线、来源索引、框架配置、工程策略及M0 BOOT任务。

## 已实际推进
- 完成迁移包导入及来源资产核对；提交后全部297条交付摘要仍匹配。
- Schema、DAG、需求追踪、上下文索引、参考向量及C11/C++17构建探针通过；CTest 2/2。
- 手工M0环境核验：Git 2.50.1、Codex CLI 0.166.0 可用；CMake 4.4.5仅安装在临时venv，非永久全局依赖。
- 当前PATH中未找到maef。仅证明当前环境无法直接调用，不证明机器其他位置不存在框架。
- 未调用外部模型、未创建替代调度器、未启动正式任务或验收。

## 当前阻塞
- 完整原始规范0/15，批准0/15；8个片段资产不能替代完整规范。
- 80项需求的original_clause仍为UNVERIFIED，14项设计决策为候选。
- framework.lock.yaml版本/提交为空，maef_adapter接口映射为空；lease、fencing、恢复、证据接口尚未验证。
- 正式任务依赖尚未满足；所有任务保持原候选状态，未标记ACCEPTED。
- Codex版本检测不代表runner、权限、恢复及框架兼容性验证完成。
- 独立评审及产品验收未执行；本报告是手工M0核对记录，不是验收引擎结论。

## 恢复入口
1. 提供15份带版本及来源的完整原始规范导出，通过stage_original.py暂存，人工核对后按审批流程导入。不要用整理稿填充原文占位。
2. 提供MAEF源码位置或安装入口及已批准版本；先只读核验真实接口，再做兼容验证。
3. 核对候选需求条款、任务验收定义和跨规范冲突；经批准冻结后才启用正式研发。
4. 使用临时环境时将 /private/tmp/uim-bootstrap-check-20261128/bin 加入PATH；该目录清理后需重建venv并安装requirements-bootstrap.txt及CMake。
5. 后续从Git、工程证据及真实MAEF状态恢复；当前未启动持续调度。

历史PROJECT_STATUS.md为初始化静态摘要；本检查点记录本次进展，不修改原始交付摘要或冻结门禁。
