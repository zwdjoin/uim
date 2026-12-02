# 历史设计来源与恢复索引

## 输入与完整性

来源包：UIM-ChatGPT-History-Recovery-20261202.zip；SHA-256 `bbf342021f8d7fb8cb6497d6cddfd1e5a7cde6e33e86ddadb97189b934a59ef4`。该导出覆盖选取的43条会话，不代表全部账户历史。导入了SOURCE_DOCUMENT_MANIFEST中18个候选设计正文；逐项SHA已与清单匹配。原始清单随文件保存在 `specifications/history/recovered-chat-drafts/SOURCE_DOCUMENT_MANIFEST.csv`。

## 正文位置和分类

18份原始正文复制到 `specifications/history/recovered-chat-drafts/`，保持原文件名与字节内容。包括SPEC-002..009不同历史版本、ARCH-001 V0.1/V0.2、CONTRACT-001、ARCH-002、TEST-001、PLAN-001、DEV-001，以及重建的SPEC-001候选。文档分类由导出清单指定：HISTORICAL_ASSISTANT_DRAFT/REVISION/AMENDMENT 或 RECONSTRUCTED_CANDIDATE_NOT_ORIGINAL。这些分类不能提升为批准规范。

- SPEC-002自动发现补充是单独assistant amendment，不代表冻结的V0.2。
- SPEC-006与ARCH-001各有历史版本；保留并列，未替维护者挑选。
- SPEC-001原文未找到；重建候选不冒充原文。
- 用户确认和原始需求摘录单独保存在 `UIM-historical-decisions-and-user-confirmations.md`。助手确认记录没有独立批准效力。

## 原始规范状态仍然有效

`engineering/source_manifest.yaml`及`specifications/history/INDEX.md`所列15份文件状态没有被本次导入改变。恢复的历史草案可帮助维护者审核/重建，但不能自动更新source_manifest、冻结ABI/Schema、registry、正式任务或门禁。
