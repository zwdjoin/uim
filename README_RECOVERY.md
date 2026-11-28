# SPEC-001 增量评审包

将本包中的 specifications/ 与 engineering/ 新增文件复制到现有 UIM 工作树（先确认干净并切换评审分支）。不替换占位或修改现有 registry、baseline.lock、source_manifest。先读重建规范、评审清单、来源及CR；独立评审后由维护者决定是否批准。

建议分支 review/spec001-recovery，提交信息 `Propose reconstructed UIM SPEC-001 baseline`。合并候选不代表审批，不允许启动M1。工程现有FILE_MANIFEST是否需更新由Codex按当前清单策略处理，勿用本包摘要替换原工程摘要。

本包校验：在解压目录执行 `shasum -a 256 -c RECOVERY_SHA256SUMS`。
