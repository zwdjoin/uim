# Context Transfer V0.1.0 集成验证报告

日期：2026-11-28（Asia/Shanghai）。基线：fbad4e5eac57c3a6db419124b8f652ccee383e3a。

## 输入与合并
- 原仓库 main 干净，与 origin/main 一致；远程 git@github.com:zwdjoin/uim.git。
- ZIP SHA-256：f408de36f3d3a52184db0458162b65a3e304681afee6a9d22c3c9a754a4e1142。
- ZIP CRC 校验通过，路径安全检查通过，独立临时目录解压；包内全部297条摘要匹配。
- 未提供独立发布的ZIP预期摘要，以上摘要仅为本次输入指纹，不构成发布者身份验证。
- 新增17个文件，更新4个文件，277个文件字节一致。完整路径见 changes.json。
- Bootstrap 后没有新增提交或有效本地修改。AGENTS.md、README.md、START_CODEX.md 只追加上下文入口；FILE_MANIFEST.sha256 使用迁移包版本。
- 使用独立 integration 分支/Worktree；未覆盖 .git、未重新初始化、未删除原有文件。按用户授权通过快进集成到 main 并普通推送。

## 实际验证
完整命令、退出码和输出见 validation.json。
- 结构校验：171任务、542依赖、80候选需求、80候选测试记录通过（包含Schema与需求反向追踪）。
- 上下文校验：15来源记录、8片段资产摘要、80候选追踪行通过。
- 参考向量：PCG32和能源整数积分通过。
- 严格冻结校验：退出2，符合当前阻塞状态；不作为产品验收通过。
- CMake/CTest 结果见 validation.json；仅为候选C11/C++17头文件探针，不代表产品功能。

## 边界及证据
15份完整规范缺失/未批准，契约未冻结，MAEF尚未验证；未改变冻结、任务状态或验收结论。
FILE_MANIFEST.sha256 保留原迁移包交付清单；本次新增的工程报告不在该历史交付清单内，由Git跟踪。
原 CONTEXT_TRANSFER_REPORT.md 和 VALIDATION_REPORT.md 保留为各自生成时的历史报告，本报告及JSON为本次执行证据。

差异空白检查：输入CSV使用CRLF，默认检查报告行尾CR；保留原始字节及摘要，使用 core.whitespace=cr-at-eol 复核。
CMake配置与构建通过，CTest 2/2通过。
