# M0工程与契约完善交付

基线main fa3c403cc3ccb7b87622dc3125471a1754ad98ce；本轮用户要求“完善M0的工程和契约”，并在中断后要求继续。本批仅manual_m0_only下的工程核查、候选工具验证和明确标记的契约提案，不是正式任务领取、M0验收或对CR-M0-001至005的批准。

## 具体交付

- 复用14个既有CT任务的计划目标，新增contracts/ct-001至014.candidate.yaml作为单一canonical候选正文，不重复实现公共ABI。每份列现有来源/方向、拟决定、原文UNKNOWN、依赖、负向验证和批准条件；当前均UNFROZEN且approval=null。
- 时间/身份/内存/Runtime/Provider优先具体化：公共128位与S1uint64隔离，C时间标量不得丢失clock/domain/epoch上下文，错误类别不照搬S1数值；借用、异步完成/取消和未知效果边界明确待决。矩阵/摘要审批模板在engineering/candidates/m0-contract-baseline-20261130/。
- 24项M0任务逐项核对交付物、required_artifacts、有效/拟议路径、验收命令及审批依赖，报告contracts/task_engineering_audit.json；没有重建任务ID或更改静态状态/路径权限。
- 完善现有tools/m0/gates.py和check_task.py：错误输入/空重复策略、链接或非普通证据文件、重复JSON/YAML键、缺参/未知任务以明确BLOCKED失败关闭；候选工具只核对结构/摘要/评审人元数据，不认证身份或输出ACCEPTED。

## 仍未生效的正式变更

schemas/time.schema.json、include/uim/candidate.h、contracts/candidate.yaml、source_manifest、正式任务、工程framework.lock/adapter、根AGENTS/config、strict和CI均不在本批生效修改范围。已批准S1只覆盖其局部组件，不能继承为全M0或公共契约批准。

14份候选可用于具体评审，不等于14项CT已验收。15份原文/批准缺口、原始AC/INV/TC、权限CR、正式执行/验收适配仍需分别处理。实际产品契约测试NOT_RUN，候选工具合成测试不计业务验收。

## 下一步与批准顺序

1. 优先评审CT001–005：确认公共身份编码/无隐式截断、时间上下文映射及跨域拒绝、内存借用、异步完成/取消、Provider生命周期。模板必须绑定精确文件摘要；未决项不默认填批准。
2. 按14项矩阵逐项恢复原文或走CR-M0-003明确的重建批准，完成独立评审及真实验证后才提出冻结。没有旧源不能把候选改FULL_ORIGINAL。
3. 对24任务实际所需的新增路径逐项审核CR-M0-002，不凭本轮报告扩权限；当前只读工程核查可独立进行。
4. 候选门禁结构通过后，正式接入仍须CR-M0-004和状态权威/可信验收决定；不要修改strict的固定阻塞来制造M0通过。
5. 框架锁/适配须基于维护MAEF实际版本及具体能力；旧0.2.5开发夹具、维护0.1.0包、历史Schema版本不是同一版本轴。S1原生例外不证明全UIM scheduler/lease/Runner已接入。

独立评审及最终实际测试结果另见本目录INDEPENDENT_REVIEW.md、VALIDATION.md和原始输出。下一会话先核对Git，再读本文件、契约矩阵及待批准字段；没有批准不要启动公共契约产品实现或关闭M0-A项。

## 本轮完成情况

准确01bfb60的14项M0工具测试通过，现有bootstrap/context通过；真实候选gate/CT002和strict均按未满足前置条件保持BLOCKED（exit2）。独立复审完成，无阻断本批候选交付问题。详见VALIDATION.md。18个旧提案漏列输出路径已形成精确建议，仍待权限CR评审。
