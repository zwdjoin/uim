# 现有MAEF能力如何与原生协作配合

仅当任务需要相应能力时读取，不以安装MAEF替代Codex原生委派，也不将文字规则当执行权限。

- 项目资料：`maef project deploy/upgrade`默认只计划，显式apply才写入；`deployment-audit`核对管理文件/项目引用。已有项目可用project-sidecar保留项目AGENTS/config；不能覆盖现有文件或手改锁以消除漂移。
- 交接恢复：`maef project handover --create/--recover`保存/读取获授权交接，不自动批准任务；部署中断按现有recover/clean契约处理，先核对外部状态，不盲目重放。
- 范围检查：`maef project scope-audit --path ... --base ... --head ... --task-id TASK-001`读取base中的任务定义，核对实际提交路径。PASS只表示路径匹配；base可信性、任务批准及业务验收另行核实，不能伪造approved字段让检查通过。
- 参考契约：`maef contract validate --path ... --schema-version 1.1`为显式只读校验；需要contracts可选依赖，缺依赖应明确失败，不临时放宽断言。
- 知识与上下文：已有session archive、knowledge capture/propose/approve/publish/reconcile及context build保留原行为。记录、提案、批准与发布不混同；不能凭本Skill创造审批来源。
- 任务状态与反馈：已有task/revision/lease/fencing原语、events、feedback等CLI仍保留。它们存在不表示完整scheduler/runner/Bridge或可信无人值守闭环已接入。原生工作流不自动创建或迁移真实数据库；确需使用这些机制时遵循项目授权和已有接口。

源码与精确版本以本次MAEF交付为准。Skill同目录sync.json绑定框架版本、维护文件与技能文件摘要，只证明同步快照，不认证身份或证明语义正确。CI发现漂移后应审查相关说明、测试和边界，再显式刷新记录；不得在CI中自动刷新来掩盖变化。

本Skill随MAEF wheel交付到安装环境的share/maef/skills/maef-native-development；不会自动写全局Codex配置或覆盖已安装的用户Skill。若曾把Skill复制到其他位置，需要按新版本差异显式更新那份副本，不能把包内更新称为外部副本已加载。

- 原生进度关联：`maef progress init/record/check/recover`显式启用项目自有账本，保留变更/任务/测试/实现提交与修订检查点。check/recover只读，不启动SQLite、不执行测试命令或自动接管任务；它的描述性阶段不替代现有正式Task状态。
