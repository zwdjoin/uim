# UIM 工程规则
默认中文报告、英文代码标识符。目标是 M5：100 个真实 C11 Core 实例、C++17 DES、虚实统一 HAL、分布式自治、完整验收。
先读 engineering/project.yaml、baseline.lock.yaml、source_manifest.yaml、framework.lock.yaml、policies、任务及关联规范。原文缺失或契约未冻结时不得正式开发受影响领域。M0 只允许归档、核对、工具验证和明确标记的候选契约实验。
- MUST：正式任务由 MAEF 调度；每次执行验证 revision、lease、fencing token、独立 Worktree 和允许路径。禁止直接改 main、其他工作区或状态数据库。
- MUST：Core 不依赖 Simulator/Studio/OS；独立设备 Context；通过 HAL 获取时间、硬件；资源有界，唯一物理能源账本；禁止世界真实值、全局路由 oracle、绕过授权。
- MUST：冻结 ABI、Schema、测试阈值不可私改；禁止空实现、假测试通过、删除断言；测试证据绑定实际提交，独立评审，受控集成；只有验收引擎可给 ACCEPTED。
- MUST：保存失败输入、日志、Git 状态、检查点及下一步；过期令牌拒绝；未知外部操作协调而非盲目重试；密钥不入日志/Git。
- SHOULD：优先复用，纵向闭环，小范围修复，确定性工具优先，按任务读取上下文。偏离建议记录理由。
- HUMAN：范围、冻结契约、重大架构、安全/验收降低、依赖许可风险、真实执行器、权限预算、框架不兼容升级、发布需维护者批准。
执行：确认需求与契约 → 实现 → 真实测试 → 修复 → 独立评审 → 集成 → 证据验收。局部阻塞继续独立任务；预算耗尽、风险、目标达成时安全停止。会话不是权威。不得假装持续调度已启动。


## Context Transfer V0.1.0
先阅读 CONTEXT.md、HANDOVER.md、START_CONTEXT_TRANSFER.md。原文状态见 engineering/context_sources.yaml；仍以 source_manifest.yaml 为冻结门禁。迁移整理稿不能替代规范。
