# 需求变更、任务、测试、提交与恢复

多Agent、跨会话或需求变化任务优先复用项目已有记录格式；项目选用MAEF轻量账本时使用本约定。普通小改动不强制建立全套过程目录。不要迁移或替换现有正式任务状态权威。

## 主Agent负责的更新点

接到需求变化时记录变更编号、来源定位、是否仍是提案、影响任务与验收；拆任务时记录依赖、允许路径、负责Agent及本次run标识。子Agent返回变更、实际命令/退出码、原始失败/成功证据、准确实现SHA及剩余问题，主Agent核对后单点写账本。

测试每次运行用新TEST ID，保存所属任务、命令、exit/result、实现SHA及项目内证据SHA256。失败记录不可覆盖为成功，复跑新建ID；NOT_RUN不能当PASS。任务DONE前必须有当前实现提交及同SHA的所需PASS记录，变更范围和前置依赖仍要满足项目规则。字段AUTHORIZED/DONE是协调记录，不认证授权或正式验收。

## 显式命令

- `maef progress init --project ROOT --project-id ID`：只在项目选用账本后显式初始化，不覆盖现有记录，不建SQLite。
- `maef progress record --project ROOT --input SNAPSHOT.json --expected-revision N --note '本次核对与变化'`：保存完整关联快照并保留历史。先读取最新revision；遇冲突重读协调，不盲目覆盖。输入结构按框架PROJECT_PROGRESS契约填写，不用假SHA或伪造审批来通过检查。
- `maef progress check --project ROOT`：只读核对引用、依赖、提交与证据。
- `maef progress recover --project ROOT`：只读恢复任务阶段、checkpoint、阻塞和下一步，并核对代码范围是否已改变；不会执行记录命令、自动领取或重放操作。

在任务分工变化、测试完成、实现提交、发现阻塞、准备交接及任务结束时记录有意义进展。未提交实现保留差异，阶段保持进行中；先形成稳定实现SHA，再测试并关联证据，最后提交记录。不要要求证据提交包含自身SHA。

## 新会话恢复

读现有AGENTS/STATUS/HANDOVER和Git实际状态，账本启用时再运行recover。证据缺失/篡改、代码范围变化、缺检查点或其他不一致时先复核，不能直接继续。记录、测试和实际Git不一致要解释差异；元数据单独提交不应被误认为实现代码改变。

TASK/STATUS/WORKLOG/HANDOVER只放必要摘要与.maef/progress.json revision引用，避免多个Agent分别维护相互矛盾的状态。项目已有数据库正式任务状态仍由既有接口管理，账本不伪装scheduler/lease/验收收据。已有project-sidecar引用正常变化应按原复核流程处理，不手改部署锁。
