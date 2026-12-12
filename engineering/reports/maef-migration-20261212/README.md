# MAEF 迁移验证记录（2026-12-12）

授权来源：本轮维护者《UIM 项目 MAEF 最新版本迁移任务》。范围仅框架迁移、兼容、验证、提交、PR，不合并、不开发产品、不改变正式状态。总 Agent 不超过3。

基线：UIM ad464d1be500d92afe95cc4b1bbbf2075ff5d3d5；工作分支原 work、干净、仅一个 worktree，无未提交修改。MAEF 5d1192fa91f4fbe69661601bd3f2165f85122c7c，0.3.25，main Python/Docs CI success，无 Release，唯一旧 tag v0.1.0=09c9c8f0e6d973214b873b6fb6feea8b519e6bad。选择经 CI 和本迁移测试验证的最新 main 固定提交，不声称正式 release。

迁移前：无 PATH MAEF CLI；边车锁0.1.0/schema1/14引用；项目 Skill0.1.0（同步检查发现副本清单不全，详 before-skill.log），项目正式框架锁未固定且unverified，进度schema1/revision2有效但陈旧。原始摘要和命令退出码见 before-*.json/log；baseline-hashes.json 保存全部原跟踪文件摘要。原产品源测试绑定上述 UIM 基线，迁移后产品源码应字节不变。

路径：保留已有 project-sidecar，禁止 init。最新升级 dry-run 拒绝项目引用漂移。0.3.25 reference-review 对 legacy 引用清单 KeyError，上游缺陷 https://github.com/zwdjoin/maef/issues/111 。使用未修改的原生过渡版本 e752f34c135911a61fe4249e784eb91387cb0144（0.1.0）复核全部实际变化引用，再用0.3.25原生 upgrade plan/apply。不手改部署锁、不在UIM复制通用能力。

项目资料：保留AGENTS/Codex配置、规范/registry/traceability/任务/知识库/历史/授权原文。仅在现有入口顶部添加最新恢复检查点，修正PR31已合并和PR32专门批准与旧摘要的差异，保留旧文。正式需求、任务、测试候选和验收不升级；工程锁status仍unverified，因为固定版本不能证明完整Runner/required_capabilities。

恢复事实：M1，C11 Core+C++17 DES+统一HAL，100真实Core目标。CORE001/002已集成；S1–S4为实验。15原规范缺失/未冻结；80REQ proposed、TC NOT_RUN、M0/M1未验收。PR1/6仍开放；PR31已合并；PR32仅批准CORE003/004，不实现产品。下一任务CORE003，然后CORE004（仅先后建议，非新增DAG边）。M1局部授权截至2026-12-16T16:00:00Z或六产品PR，现1/6；旧S4授权到期。本次授权不覆盖产品实施。

宿主：0.3.25包内Skill和项目副本逐文件核对；主Agent显式读取上游新版Skill。插件旧副本不自动覆盖，全局配置不改；宿主自动发现/加载项目副本仍UNKNOWN，不宣称Runner已验证。



## 实测验证与差异

- 前后 Debug：根Core/ABI 6/6，S1 15/15，S2 1/1，S3 2/2，S4 19/19，全部通过。迁移后Core ASan+LeakSanitizer、UBSan各6/6。结构、测试向量、上下文校验通过；M0回归8/8。正式strict前后均exit2（现有缺原文/冻结门禁，不豁免）。产品代码完全未变，测试源绑定基线ad464d1；实际命令/环境/退出码见同名json/log。
- MAEF官方pytest全套359 passed + 62 subtests passed。首次以unittest运行缺pytest导致两个模块导入失败，失败日志保留；安装pytest后按官方pytest入口全套通过。Skill首次检查因为遗留MIT LICENSE未在新版清单出现而MISMATCH；通过git mv将许可逐字保留到`.agents/skills/MAEF-LICENSE`，未删许可；最终上游/项目/包内Skill均MATCH，0.3.25同步检查PASS。
- 原生deployment-audit CLEAN，重复upgrade plan所有entry=keep；重复apply成功。原生recover rollback后逐项比较before_sha256全部相等，重新plan/apply成功。这一原生回退仅覆盖受管模板和部署锁；整个迁移还须通过Git回退恢复Skill、工程锁、进度及入口。
- 旧部署0.1.0与项目Skill0.1.0来源声明没有可认证的单一上游SHA（项目副本清单含非上游文件/组合内容），不将旧摘要中的某个SHA当成确定来源。可定位迁移前完整快照是UIM ad464d1；新版源码/运行包固定5d1192fa91f4fbe69661601bd3f2165f85122c7c。运行环境隔离于/workspace/work/maef-0.3.25，不改系统/全局Codex配置。
- reconciliation.json逐文件核对全部原跟踪文件：除明示迁移路径及许可R100移动外，产品、正式REQ/TC、任务、依赖、知识库、规范原文、验收、授权与历史均字节不变。171任务/542依赖边、80REQ/80TC保持。原progress revision1/2原文不变；追加revision3/4，revision4纠正独立验证发现的引用数量错误，未覆盖旧历史。账本schema1继续兼容，不重新init，也不为使用最新工具强制转schema3。
- 最新recover的产品检查点绑定PR31实际源码head，实时识别CHECKPOINT_MERGE_RECONCILED；顶层NEEDS_REVALIDATION/exit1及ready_to_resume=false源于明确的正式门禁/未授权认领阻塞，不是框架恢复失败。产品源码checkpoint与迁移分支tip刻意分开，禁止把账本tasks=0理解为无产品研发成果。根HANDOVER首节覆盖陈旧摘要，旧记录原文保留。

## 独立恢复验收

独立Agent recovery_review无原会话历史，先按项目入口/知识/授权/实时GitHub/新版recover恢复，再读迁移证据和diff。准确识别目标、架构、M1阶段、已集成CORE001/002与实验边界、80proposed/TC NOT_RUN、未验收M0/M1、当前迁移授权、PR32两个已批准局部范围及下一CORE003/004、S4授权过期、M1期限、阻塞和测试来源。结论PASS（保留以下兼容限制）。发现14/9引用错误后追加修正，并核对许可R100保留。最终精确head的独立技术评审与CI结论以PR评论/Checks为权威，不预填未来状态。

## 已知限制与可复现恢复

上游Issue111仍OPEN。原生升级保留14项legacy external_references，并未转9项；后续项目引用合法变更仍须用固定旧版原生reference-review桥接。新版审计、progress/check/recover、模板upgrade可用；不能宣称最新reference-review对旧锁已修复。现有项目AGENTS/配置、工程adapter/required_capabilities及正式Runner验证没有被升级工具代替。宿主自动发现/实际加载项目副本仍UNKNOWN，主Agent只证明显式读取新版源文件。

后续新环境：Python>=3.11；从独立MAEF仓库检出5d1192fa91f4fbe69661601bd3f2165f85122c7c，隔离venv安装`.[contracts]`。加载UIM `.agents/skills/maef-native-development/SKILL.md`并核对sync；执行`maef project deployment-audit --path UIM_ROOT`、`maef progress check --project UIM_ROOT`、`maef progress recover --project UIM_ROOT --summary --remote`。如需引用复核，另检出e752f34c135911a61fe4249e784eb91387cb0144，先审查全部引用变化，以`PYTHONPATH=LEGACY_ROOT/src python -m maef project reference-review ...`计划/显式apply，再用新版upgrade计划/apply。精确参数见legacy-reference-plan.json/log和对应apply日志，计划绑定绝对路径/HEAD/摘要，新环境须重新生成，禁止重放旧计划/日志或手改锁。

## 回退

本PR未获合并授权，不启用auto-merge。未集成时可继续使用main/ad464d1独立checkout及旧运行环境，保留迁移分支和证据。若将来经授权合并后需回退，应对本PR实际迁移提交逆序git revert，保留历史，不reset/强推。完整Git回退将在隔离clone对原文件摘要及ledger历史核验，结果见full-rollback.json。部署进行中仅用对应原生operation recover，不能把Git回退替代外部未知操作对账；现有操作均complete/rolled_back。原生recover只管理模板/锁，不回退项目资料。

完整Git回退实测：在隔离clone逆转迁移实现提交454e8a9，1018个原跟踪文件全部摘要一致，index对ad464d1差异为空；主工作区未受影响。详full-rollback.json。许可证回到原路径、progress历史及所有原项目入口亦恢复；迁移证据/新增Skill随revert撤销，原Git提交仍保留。迁移后独立恢复初步PASS；精确最终head技术评审见PR。
