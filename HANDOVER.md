# ChatGPT ↔ Codex 双向交接检查点
核实日期：2026-11-28（Asia/Shanghai）。事实基线：9266ea2805f37d75dccfd68f1e870183aa98f356。
实际Git根目录：/Users/zwd/work/project/uim/uim-bootstrap-v0.1.0（父目录本身不是仓库）。
远程：git@github.com:zwdjoin/uim.git。核实开始时main与origin/main一致，工作区/暂存区干净，无未推送main提交；另3个既有Worktree均干净，未修改。原始快照见engineering/handover/INSPECTION.json。
本轮分支handover/chatgpt-codex-20261128，独立Worktree /private/tmp/uim-handover-20261128。仅正常推送此分支，不合并main。最终提交以该远端分支HEAD为准，提交不自包含自己的SHA。

## 当前事实与历史材料
Bootstrap在fbad4e5、Context Transfer在3306792已提交推送main；原“此包未推送”描述仅适用于旧迁移时点，现已纠正。
M0审计0fba732、整改实现e56f8e2、提交绑定证据9266ea2均在基线历史中。
engineering/reports/M0_AUDIT_REPORT.md、M0_REMEDIATION_STATUS.md及m0-remediation/commit_verification.json保留原时点含义；本轮只复核文档结构与来源，不重新宣称旧运行是本轮测试。
已完成24项M0定义细化、8项候选单测、MAEF离线49+26项及Codex Skill/JSONL/结构化输出夹具；证据见上述整改目录。真实角色加载、UIM框架闭环、可信版本/签名未完成。
本轮走manual_m0_only文档整理授权，无正式任务领取、revision、lease或fencing token；无产品业务实现或新状态数据库。

## 来源与效力
- 完整原文：15份均未恢复/批准，source_manifest.yaml仍缺失，baseline.lock仍proposed/approved=false。
- 历史片段：4份文档、8个资产，engineering/context_sources.yaml可定位；不包括SPEC-001/002的全文或片段。
- 上下文整理稿：CONTEXT.md，不替代原文。
- SPEC-001重建候选：specifications/recovery/UIM-SPEC-001.RECONSTRUCTED.v0.1.0.md，REC-0.1.0；本轮从Downloads逐字归档，原包清单校验通过。之前未入Git，本交接分支首次保存；不是main上的已批准规范。
- 方向确认：engineering/decisions/context_decisions.yaml的user_confirmations D1–D9，唯一确认来源是本轮用户提示词。与既有候选ADR索引区分。
- 已批准规范/冻结契约：未取得证据；contracts/candidate.yaml明确UNFROZEN。CR-M0-001至005仍待审批，CR-SPEC001-RECOVERY-001仍PROPOSED。
恢复包的base_commit a859152和随附review/validation是历史材料，不代表对当前HEAD独立评审；其“审核材料”不能直接算已批准。
SPEC-002仅有缺失占位；输入整理见engineering/handover/SPEC002_INPUT.md。

## 职责与双向流程
ChatGPT：需求、架构、规范、变更提案、独立评审。独立评审须记录评审人/角色、确切提交、问题及结论，不能把同一作者自述当独立评审。
Codex：代码实现、编译测试、缺陷修复和获授权研发执行；本轮另获授权整理交接文档。
MAEF：独立任务协调和工程状态；UIM不重建框架。
ChatGPT输出→标来源/效力的候选规范或CR→独立评审及维护者审批→Codex在隔离分支执行→实际测试与commit证据→ChatGPT读取准确分支/提交。聊天方向确认不是全文审批。
原文缺失时新正文必须RECONSTRUCTED/候选/未批准；维护者批准前不改变原文占位、source_manifest或冻结指针。

## 阻塞、责任方与下一步
|事项|责任方/所需输入|
|---|---|
|原始全文或来源证明|用户/ChatGPT提供原始对话全文导出、版本、章节和来源|
|SPEC-001候选评审|ChatGPT独立评审确切候选提交；维护者决定是否审批，D1–D9不是全文批准|
|SPEC-002|ChatGPT先核对输入包，优先恢复原文；无法恢复则另起RECONSTRUCTED候选，不覆盖占位|
|契约/权限/门禁CR|维护者审批具体版本与影响；Codex仅在批准后接入|
|MAEF可信版本和UIM签名闭环|框架维护者/用户提供可信构建、外部trust及独立签名身份；Codex按真实接口适配|
下一项安全任务：ChatGPT读取SPEC002_INPUT.md及现有SPEC-001候选，列SPEC-002恢复/候选编写差异与待决项。不能启动M1。

## ChatGPT读取顺序
务必选择本交接分支HEAD（不是仅main）。先读HANDOVER.md，再读engineering/handover/SPEC002_INPUT.md、engineering/decisions/context_decisions.yaml、SPEC-001恢复候选及engineering/recovery/SPEC001_REVIEW.md，最后读当前M0整改报告、CONTRACT_CONFLICTS和CR。
本轮检查证据见engineering/handover/VALIDATION.json；原始Git/来源快照见INSPECTION.json。main仍保留旧HANDOVER，交接改动仅在独立分支。
