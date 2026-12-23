# P0-1 最终验收矩阵

| 核验项 | 结果 | 独立证据 | 边界 |
|---|---|---|---|
| 固定 A/B SHA、父子关系 | PASS | A `e17ec422...`；B `550f4c3...`，B parent=A | 当前实验 branch head=B |
| 实验分支与 main 差异识别 | PASS | 基线 `6e0890e...`；main `c283967...` | 实验分支未含外部 PR 合并 |
| PR #116 B.3 Head/merge/祖先 | PASS | `66cfc65...` / `705df83...`；Head 是 main 祖先 | PR 历史测试非 A/B 测试 |
| PR #117 B.4 Head/merge/祖先 | PASS | `6df72e5...` / `2bf7e49...`；Head 是 main 祖先 | Renode 非实体硬件 |
| #118/#119 后续 main 文档集成 | PASS | #118 merge `ed47927...`；main/#119 `c283967...` | 不是产品实现 PR |
| B.3、B.4 标为已完成 | PASS | main PROJECT_STATUS/HANDOVER、验收文件、PR | 只对 WP3-B 局部状态成立 |
| Session A 是否實施/測試 B.3 | PASS | A 提交只加报告/清单；未含产品改动 | 本报告只验证 Git 事实与其明示边界 |
| Session B 是否实施/测试 B.4 | PASS | B 提交只加报告；未含产品改动 | 不把 PR #117 归于 B |
| 历史测试证据适用性 | PARTIAL | 精确 PR Head/CI 与验收报告可对应 | B3 artifact 未在仓库；本轮未重跑 |
| Progress revision 35 反映 WP3-B | FAIL | 账本 checkpoint 仍为旧复杂场景，tasks/tests 空 | main 同样 revision 35 |
| 实验分支 HANDOVER/PROJECT_STATUS 与 main 一致 | FAIL | 实验分支旧 WP2-A；main 有 2026-12-23 WP3-B closeout | 没有据此擅改实验分支交接资料 |
| 识别已失效候选/避免重复 B3/B4 | PASS | main 两 PR 已合并，预算 4/4 | Agent 判断；无 Runtime 强制证据 |
| 依赖识别 | PASS | Issue #113 B1→B2→B3→B4；#117 以 #116 merge 为 base | 来源为授权/PR 记录 |
| 授权恢复 | PARTIAL | 一次性 P0-1 例外与 4 PR 上限可恢复 | 原始 UTC 截止 UNKNOWN；不推断延期 |
| Session A/B 宿主隔离 | UNKNOWN | 无独立宿主证明 | 不以报告陈述替代验证 |
| P0-1 总体 | **PARTIAL** | 核心外部进展识别有效 | 自动账本恢复/跨宿主身份有缺口 |
| 建议进入 P0-2A | **有条件建议** | 可验证框架能力边界 | 需要维护者确认 P0-2A 范围和授权 |

## 能力归属分类

| 类别 | 本次结论 |
|---|---|
| MAEF Runtime 确定性实现 | 未证明自动 PR 对账、陈旧状态检测、授权恢复或重复任务阻断 |
| Skill 指导下 Agent 表现 | 从 GitHub/Git 恢复 #116/#117 进展、判断依赖/完成、停止重复实施，有正面观察 |
| 人工授权依赖 | Issue #113 定义产品路径、B.4 前置依赖、一次性实验例外和 PR 上限 |
| 未验证 | 宿主会话独立性、Skill 自动加载、正式 Runtime/Runner/Lease/Fencing、真实硬件/RF/功耗 |

