# 设计规范完整性审计

完整原文0/15，批准0/15。4份规范有8个片段资产，其余11份无片段。片段摘要匹配只证明资产未改变；来源真实性与全文章节完整性不能从摘要推出。

|ID|预期版本|规范路径|当前来源状态|片段数|冻结|
|---|---|---|---|---|---|
|UIM-SPEC-001|未知|specifications/domain/UIM-SPEC-001.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-002|未知|specifications/domain/UIM-SPEC-002.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-003|未知|specifications/domain/UIM-SPEC-003.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-004|未知|specifications/domain/UIM-SPEC-004.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-005|未知|specifications/domain/UIM-SPEC-005.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-006|未知|specifications/domain/UIM-SPEC-006.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-007|未知|specifications/domain/UIM-SPEC-007.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-008|未知|specifications/domain/UIM-SPEC-008.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-SPEC-009|未知|specifications/domain/UIM-SPEC-009.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-ARCH-001|0.2.0|specifications/architecture/UIM-ARCH-001.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-CONTRACT-001|0.1.0|specifications/contracts/UIM-CONTRACT-001.md|MISSING_FULL_ORIGINAL|0|BLOCKED|
|UIM-ARCH-002|0.1.0|specifications/architecture/UIM-ARCH-002.md|PARTIAL_EXCERPTS|2|BLOCKED|
|UIM-TEST-001|0.1.0|specifications/testing/UIM-TEST-001.md|PARTIAL_EXCERPTS|2|BLOCKED|
|UIM-PLAN-001|0.1.0|specifications/planning/UIM-PLAN-001.md|PARTIAL_EXCERPTS|2|BLOCKED|
|UIM-DEV-001|0.1.0|specifications/development/UIM-DEV-001.md|PARTIAL_EXCERPTS|2|BLOCKED|

全部预期规范文件包含MISSING_FULL_ORIGINAL占位。已有版本号是预期值，不是全文版本认证。source_manifest仍明确缺失；context_sources中的PARTIAL_EXCERPTS仅描述片段，不与冻结缺失状态矛盾。

恢复要求：逐份获得原始全文、版本、来源定位、全部章节；暂存工具只记录字节和待核验状态，人工核对并按CR审批后才可导入。80条原文条款与原AC/INV/TC映射仍需核对。禁止以CONTEXT或候选决策替代全文。
