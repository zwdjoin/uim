# P0-1 证据清单

本清单只列本次审计实际读取的 Git 对象及仓库文件。GitHub PR/Issue 评论和 CI 记录通过对应链接/编号引用；没有把未下载的外部 artifact 记作本地校验对象。

| 证据 | SHA/路径 | 用途 | 适用性 |
|---|---|---|---|
| Session A commit | `e17ec422502ade48c1a2d6772a43e7dcb503a040` | 父提交、文件变更、A 报告内容 | Git 对象直接核验 |
| Session B commit | `550f4c363682678fb2327d4913092c3579a38c01` | 父提交、文件变更、B 报告内容 | Git 对象直接核验 |
| Experiment baseline | `6e0890e25a6c8a51d670506abd2a672b6655a7b1` | A/B 与外部 PR 的起点关系 | Git 历史 |
| Current main | `c2839672d5c09f5c20f45e88cd443e9102504862` | 最新 main、#119 集成 | `git ls-remote`、fetch |
| PR #116 | Head `66cfc65aad40fb5bd20432f80daa08cd38c12866`; merge `705df83753082f0bfc0a298caf98c38ec9eebb04` | B3 完成/祖先/CI/review | https://github.com/zwdjoin/uim/pull/116 |
| PR #117 | Head `6df72e5266676088a3f37d154d12e239fdec9291`; merge `2bf7e4933ca575c08d28802a787756c9ff51bc57` | B4 完成/祖先/CI/review | https://github.com/zwdjoin/uim/pull/117 |
| PR #118 | Head `88bed59830faf939a3f47610304e10a458c7631d`; merge `ed479275e7d91ac8e18b28a85597495d56972317` | 文档收尾集成 | https://github.com/zwdjoin/uim/pull/118 |
| Issue #113 | https://github.com/zwdjoin/uim/issues/113 | 任务、依赖、路径、阶段授权 | 原授权 UTC 生效/截止时间 UNKNOWN |
| `PROJECT_STATUS.md` on main | `c283967:PROJECT_STATUS.md` | 当前阶段与交付状态 | main authoritative snapshot |
| `HANDOVER.md` on main | `c283967:HANDOVER.md` | 当前交接与授权边界 | main authoritative snapshot |
| `.maef/progress.json` on main/experiment | revision 35 | 账本新旧状态比较 | 仍为旧 checkpoint；未解释 WP3-B |
| `engineering/reports/product-mvp/wp3-b/WP3-B3-ACCEPTANCE.md` | main | B3 测试、PR、Review 证据 | 历史记录；本轮未重跑 |
| `engineering/reports/product-mvp/wp3-b/WP3-B4-ACCEPTANCE.md` | main | B4 测试、PR、Review 证据 | 历史记录；本轮未重跑 |
| `engineering/reports/product-mvp/wp3-b/evidence/b4/**` | main | Host/Robot/build 日志 | 文件存在；本轮未重算所有 hash |
| CI | #116 runs `51335757568`, `51335757618`, `51335757544`, `51335757552`; #117 `51340472878`, `51340472979`, `51340472869`, `51340472941`; merge-main runs 见 B3/B4 acceptance 和 HANDOVER | 精确 Head 与合并后 CI | macOS skipped 不计通过 |
| Independent reviews | #116 `issuecomment-7992985578`; #117 `issuecomment-7993844919` | 精确 Head Review | PR 记录 PASS |

## 本次未执行/未验证

- 未运行 B3/B4 产品测试、Renode、构建或 CI；未下载 PR artifact；未验证真实硬件/RF/功耗。
- 未读取 A/B 聊天历史；未证明 A/B 宿主 Session 身份互异或物理隔离。
- 未运行 MAEF CLI/Runtime；未验证宿主自动 Skill 加载、Runner、Lease/Fencing。
- 本次 SHA256SUMS 只校验本交付文件，不宣称对 PR artifact 重新计算摘要。

