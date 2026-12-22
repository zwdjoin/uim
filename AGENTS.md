# UIM 工程规则
默认中文报告、英文代码标识符。目标是 M5：100 个真实 C11 Core 实例、C++17 DES、虚实统一 HAL、分布式自治、完整验收。

## 产品知识加载
新会话先读 CONTEXT.md，再按任务读取 engineering/knowledge/README.md 与 PRODUCT_VISION.md、PRODUCT_SCOPE.md、PRODUCT_CAPABILITIES.md、engineering/knowledge/DOMAIN_MODEL.md、PRODUCT_ROADMAP.md。测试/需求问题另读 engineering/knowledge/TEST_AND_ACCEPTANCE.md 和现有registry/traceability资产。独立理解测试题与判分标准在 engineering/knowledge/INDEPENDENT_KNOWLEDGE_TEST.md，最近结果在 engineering/reports/product-knowledge/INDEPENDENT_REVIEW.md。AGENTS.md只定义加载与遵循方式，不复制详细产品内容。
知识来源必须分层：用户明确确认方向 > 获批冻结原规范 > 当前代码/测试用于判断实现事实 > 历史助手草案/重建稿仅作候选。当前source_manifest完整原文/批准状态、candidate REQ/TC、M0/M1和实验/正式验收边界见知识索引；不得从草案、测试名、PR合并或实验结果推导正式需求或验收。新功能推理按engineering/knowledge/REASONING_RULES.md记录来源、推导、边界、接口、安全/资源、测试、依赖和审批；未经批准不改正式需求基线。
按当前任务按需加载上下文：先核对实际仓库、分支、工作区状态和最新交接，再读取直接相关的项目规则、任务、契约与测试入口；不要默认通读全部历史规范、矩阵或旧评审报告。原文缺失或契约未冻结时，不得对受影响范围声明正式基线或验收。已有明确授权的产品实验可在批准范围和路径内继续开发与测试，并保持实验属性；不改变正式任务状态、冻结契约、M0/M1门禁或验收结论。
- MUST：正式任务由 MAEF 调度；每次执行验证 revision、lease、fencing token、独立 Worktree 和允许路径。禁止直接改 main、其他工作区或状态数据库。
- MUST：Core 不依赖 Simulator/Studio/OS；独立设备 Context；通过 HAL 获取时间、硬件；资源有界，唯一物理能源账本；禁止世界真实值、全局路由 oracle、绕过授权。
- MUST：冻结 ABI、Schema、测试阈值不可私改；禁止空实现、假测试通过、删除断言；测试证据绑定实际提交，独立评审，受控集成；只有验收引擎可给 ACCEPTED。
- MUST：保存失败输入、日志、Git 状态、检查点及下一步；过期令牌拒绝；未知外部操作协调而非盲目重试；密钥不入日志/Git。
- SHOULD：优先复用并完成产品纵向闭环，按任务风险选择必要验证；不做无关全量审计。
- SHOULD：简单任务由单 Agent 直接完成；仅在能缩短独立工作或降低风险时使用原生子 Agent。同一功能的会话恢复和修复复用现有分支，不机械新建分支。
- SHOULD：面向用户默认用中文简要说明实际功能、运行验证和下一步；避免堆内部编号、提交号及流程状态，细节放在现有技术记录中。
- HUMAN：范围、冻结契约、重大架构、安全/验收降低、依赖许可风险、真实执行器、权限预算、框架不兼容升级、发布需维护者批准。
执行：确认需求与契约 → 实现 → 真实测试 → 修复 → 独立评审 → 集成 → 证据验收。局部阻塞继续独立任务；预算耗尽、风险、目标达成时安全停止。会话不是权威。不得假装持续调度已启动。


## Context Transfer V0.1.0
先阅读 CONTEXT.md、HANDOVER.md、START_CONTEXT_TRANSFER.md。原文状态见 engineering/context_sources.yaml；仍以 source_manifest.yaml 为冻结门禁。迁移整理稿不能替代规范。

## MAEF Skill 启动（强制）

- 每个新 Codex 会话在开始研发、调试、测试、Git 写操作或项目恢复前，必须显式激活项目已安装的 `$maef-native-development` Skill；仅读取本文件、看到 Skill 文件存在或知道 MAEF 版本，不代表 Skill 已激活。
- 激活后，按 Skill 的任务路由读取本次操作必需的 References；Git 操作、授权判断、项目恢复、测试/验收和 PR 集成前，先读取对应规则，不要求一次性加载全部 References。
- 区分 Skill 已安装、宿主已发现、当前会话已激活和具体规则已读取。没有当前会话的宿主证据，不得声称已加载。
- 如果 Skill 不可用或激活失败，报告 MAEF 流程未激活；不得声称符合 MAEF 规则，不得伪造 lease/fencing token，也不得绕过本文件已有的授权、安全和质量门禁。只继续明确允许的只读检查，并说明阻塞。

## 可选异构 Agent 指导

- 任务复杂度、风险和并行收益适合时，可参考 [HETEROGENEOUS_AGENT_GUIDE.md](docs/development/HETEROGENEOUS_AGENT_GUIDE.md) 选择子 Agent 模型；简单任务由主 Agent 直接完成。该指南是可选建议，不新增门禁，也不替代 MAEF、授权或工程质量规则。
