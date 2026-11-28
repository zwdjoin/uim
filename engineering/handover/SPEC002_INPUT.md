# SPEC-002：ChatGPT继续工作的输入包
本文件是输入索引和缺口说明，不是SPEC-002新规范正文。状态：缺完整原文；没有发现重建候选；不批准、不冻结。

## 检索及来源
本地所有分支/获取后的remote refs、可达路径历史、4个既有Worktree及project/Downloads深度5名称检索见INSPECTION.json。SPEC-001发现Downloads重建包，SPEC-002未发现全文/候选。
检索不覆盖不可访问的历史ChatGPT附件、回收站、其他机器或未命名为SPEC的离线文件，不能证明全球不存在原文。
specifications/domain/UIM-SPEC-002.md是MISSING_FULL_ORIGINAL占位；engineering/source_manifest.yaml版本/摘要为空、approved=false；context_sources对应assets为空。没有可冒充原文的SPEC-002专属片段。
其他领域历史片段可从specifications/history/INDEX.md、engineering/context_sources.yaml查看，不等同SPEC-002来源。

## 现有输入（均需核对效力）
- CONTEXT.md的“不可丢失的设计意图”：自动发现，Profile预期/Manifest事实，Supported/Present/Available/Desired/Active/DataQuality分离；整理稿。
- specifications/recovery/UIM-SPEC-001.RECONSTRUCTED.v0.1.0.md §3、§4.2：已有重建候选，未批准。
- engineering/decisions/context_decisions.yaml：CTX-DEC-001为候选；user_confirmations D1–D9仅方向确认，D2特别禁止管理台代替真实发现。
- contracts/candidate.yaml、include/uim/candidate.h、schemas/time.schema.json：当前未冻结候选表示；engineering/candidates/time.uint64.schema.json是待审批修订候选。
- engineering/reports/CONTRACT_CONFLICTS.md；engineering/CONTEXT_OPEN_ISSUES.md的001/006/007/008/009/011：时间域、资源状态、安全授权、执行权、HAL所有权及验收边界。
- engineering/change_requests/CR-M0-001.yaml至005、CR-SPEC001-RECOVERY-001.yaml：全部仍为提案/待批准。
- engineering/tasks/M0/UIM-ENG-CT-006.yaml及engineering/remediation/m0_task_acceptance.yaml：设备能力Schema的候选交付定义，不是产品实现。

## 相关候选需求与原始追踪
权威候选索引为registry/requirements.yaml；测试定义registry/test_cases.yaml均NOT_RUN/executable=false；engineering/traceability/source_traceability.csv的原始条款均UNVERIFIED。以下关联为本次整理入口，不新增需求或确认原始条款映射。

|需求|标题|已有任务引用|测试引用|
|---|---|---|---|
|MVP-REQ-002|C11公开ABI|UIM-ENG-CT-003|TC-CAND-002|
|MVP-REQ-004|公共时间语义|UIM-ENG-CT-002|TC-CAND-004|
|MVP-REQ-007|自动发现能力|UIM-ENG-CAP-002|TC-CAND-007|
|MVP-REQ-008|多个能力实例|UIM-ENG-CAP-001|TC-CAND-008|
|MVP-REQ-009|动态增加移除|UIM-ENG-CAP-007|TC-CAND-009|
|MVP-REQ-010|能力清单|UIM-ENG-CAP-004|TC-CAND-010|
|MVP-REQ-011|Manifest增量同步|UIM-ENG-MSG-007|TC-CAND-011|
|MVP-REQ-012|Desired Reported分离|UIM-ENG-CAP-006|TC-CAND-012|
|MVP-REQ-013|四种设备模板|UIM-ENG-SCN-003|TC-CAND-013|
|MVP-REQ-014|Provider替换|UIM-ENG-CORE-008|TC-CAND-014|
|MVP-REQ-015|管理台识别能力|UIM-ENG-STUDIO-005|TC-CAND-015|
|MVP-REQ-016|资源自动发现|UIM-ENG-RES-001|TC-CAND-016|
|MVP-REQ-028|真实值观测隔离|UIM-ENG-SENSOR-001|TC-CAND-028|
|MVP-REQ-047|能力选择|UIM-ENG-TASK-004|TC-CAND-047|
|MVP-REQ-056|能力授权|UIM-ENG-SEC-003|TC-CAND-056|
|MVP-REQ-066|Virtual HAL兼容|UIM-ENG-HAL-002|TC-CAND-066|
|MVP-REQ-078|虚实Core复用|UIM-ENG-CORE-001|TC-CAND-078|
|MVP-REQ-079|Schema编码|UIM-ENG-CODEC-002|TC-CAND-079|

## 缺口与下一步
需明确：设备/能力/实例身份生命周期；六维状态之间的合法转移与因果；Provider枚举、热插拔及故障；Profile/Desired配置与Reported/Manifest同步；版本/增量丢失/乱序恢复；权限/资源/能源/时间域关联；C ABI所有权、错误码和编码；独立负面测试及原AC/INV/TC编号。以上为待回答问题，不是冻结设计。
优先由用户/ChatGPT提供完整原文和来源。确实无法恢复时，ChatGPT编写独立RECONSTRUCTED候选，明确版本、来源依据、未决问题和差异，提交独立评审及维护者审批。不能覆盖domain占位或用D1–D9自动关闭原文阻塞。
