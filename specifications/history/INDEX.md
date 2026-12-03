# 历史原文归档索引

完整原文0/15。以下状态不改变 source_manifest.yaml 的冻结门禁。新摘录与原Bootstrap片段分别保存；CONTEXT.md是整理稿而非原文。

| ID | 状态 | 规范目标路径 |
|---|---|---|
| UIM-SPEC-001 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-001.md` |
| UIM-SPEC-002 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-002.md` |
| UIM-SPEC-003 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-003.md` |
| UIM-SPEC-004 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-004.md` |
| UIM-SPEC-005 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-005.md` |
| UIM-SPEC-006 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-006.md` |
| UIM-SPEC-007 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-007.md` |
| UIM-SPEC-008 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-008.md` |
| UIM-SPEC-009 | MISSING_FULL_ORIGINAL | `specifications/domain/UIM-SPEC-009.md` |
| UIM-ARCH-001 | MISSING_FULL_ORIGINAL | `specifications/architecture/UIM-ARCH-001.md` |
| UIM-CONTRACT-001 | MISSING_FULL_ORIGINAL | `specifications/contracts/UIM-CONTRACT-001.md` |
| UIM-ARCH-002 | PARTIAL_EXCERPTS | `specifications/architecture/UIM-ARCH-002.md` |
| UIM-TEST-001 | PARTIAL_EXCERPTS | `specifications/testing/UIM-TEST-001.md` |
| UIM-PLAN-001 | PARTIAL_EXCERPTS | `specifications/planning/UIM-PLAN-001.md` |
| UIM-DEV-001 | PARTIAL_EXCERPTS | `specifications/development/UIM-DEV-001.md` |

使用暂存工具导入原始文件，按版本及摘要审查。保留旧版本；禁止以重建稿覆盖历史。

## 2026-12-02 ChatGPT历史恢复资料

现保留18份来源已核验的助手历史设计正文于 `specifications/history/recovered-chat-drafts/`，具体消息ID、类型、版本和SHA见该目录的 `SOURCE_DOCUMENT_MANIFEST.csv` 与 `engineering/knowledge/history/RECOVERY_INDEX.md`。恢复正文仍属历史草案/修订/重建候选，不改变上表source_manifest状态。SPEC-001为reconstructed candidate；SPEC-002自动发现补充为单独assistant amendment；不得直接覆盖expected_path或标记approved。用户确认摘录独立存于 `engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md`。

## 2026-12-03 规范转化评审准备

对既有 18 份归档消息逐份核验 SHA-256 与字符数，均匹配 `recovered-chat-drafts/SOURCE_DOCUMENT_MANIFEST.csv`。此结果确认归档消息保存完整，不证明原始正式规范完整或已批准。逐规范恢复/版本/审批对照及首批 Core 评审候选见 `specifications/candidates/core-freeze/README.md`。本次不改变 `source_manifest.yaml`、本索引前表状态或 M0/M1 门禁；候选未获维护者批准、未冻结。

## 2026-12-03 CORE-001 局部批准与产品实现更新

上方“候选未获批准”的评审准备记录仅代表其当时时点。随后维护者批准五份首片候选在 CORE-001 直接依赖范围内使用；SPEC-001 保留 RECONSTRUCTED 来源，未伪称原文。PR #28 合并提交 `6fa9d64656ce97b7cfad69a477811c36147d7abc` 保存具体候选与批准摘要；PR #29 产品合并提交 `f5c046a48bae3d48ef7da9cf5bd72b0b80a8e9d3` 保存生命周期实现。这不是完整15份规范的全局批准或冻结，不修改前表/source_manifest。

本轮 M1 阶段授权入口为 `engineering/recovery/product-mvp/AUTHORIZATION.json#m1_stage`。后续契约组滚动设计、评审及具体批准分别记录；CORE-002 尚未获具体产品实施写权。复用18份归档正文，不重复历史会话恢复。
