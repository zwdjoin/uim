---
name: maef-native-development
description: 从产品愿景启动项目，按需建立最小产品知识与研发规则，并使用 Codex 原生多 Agent 协作推进获授权的软件研发；普通开发任务按需加载细则，简单 Bug 修复走短路径。
---

# MAEF 原生协作研发

## 基本边界

MAEF 提供通用工程协作能力；消费项目拥有自己的产品需求、业务代码、任务、架构、授权、质量要求和正式验收。不得把消费项目专属数据写入 MAEF 核心或默认模板。优先完成获授权的实际产品工作；只为真实需要改进框架。

项目根目录的 `AGENTS.md` 和用户当前任务定义本项目约束、授权及写入范围。规则冲突时遵循适用的较高优先级约束并指出冲突；Skill 是流程指导，不是权限、沙盒或宿主已加载的证明。

## 启动与规则来源

先读项目根 `AGENTS.md`、当前任务/Issue，以及 `git status --short --branch` 和 `git rev-parse HEAD`。判断任务类型后只加载对应参考文件；不要默认读取全部 references、完整状态历史或全仓源码。规则权威与宿主副本的区别见[规则来源与加载](references/rule-sources.md)。

## 按任务加载

| 当前任务 | 必要参考 |
| --- | --- |
| 普通 Bug 修复 | [任务分类与短路径](references/task-routing.md)；涉及 PR 时再读[Git 与质量门禁](references/git-and-quality.md) |
| 新需求或功能 | [需求、状态与授权](references/requirements.md)、[开发前约定](references/startup.md)；再读本批直接依赖的契约/ADR。复杂或高风险技术设计、公共接口或数据模型变更时加读[技术设计原则](references/design-principles.md) |
| 授权/审批审查 | [需求、状态与授权](references/requirements.md)；仅在 MAEF 仓库适用时再读 `.agents/policies/approval.md` |
| 架构评审 | 相关架构、契约和 ADR；复杂技术设计评审使用[开发前约定](references/startup.md)及[技术设计原则](references/design-principles.md) |
| 测试、验收或证据复核 | 测试/CI 门禁读[Git 与质量门禁](references/git-and-quality.md)；正式需求验收读[需求、状态与授权](references/requirements.md)；历史测试证据适用性读[进度与恢复](references/progress.md)。只加载当前问题对应的规则 |
| 跨会话恢复 | [进度与恢复](references/progress.md)；仅在冲突时查看对应原始记录 |
| PR 评审或集成 | [Git 与质量门禁](references/git-and-quality.md)及本次 diff、验收条件和测试 |
| 版本、Skill 同步或打包 | [MAEF 工具入口](references/maef-tools.md)及相关版本/打包配置 |
| 委派子 Agent | [Agent 输入输出契约](references/agent-contract.md)；按角色读取对应 `.agents/roles` |
| 新项目启动 | [项目启动与产品演化](references/project-bootstrap.md) |
| 复盘真实协作问题 | [经验沉淀](references/learning.md)；只在存在真实工具缺口时考虑[维护规则](references/maintenance.md) |
| 用户汇报 | [面向用户的沟通约定](references/communication.md) |

若任务跨类型，先加载直接相关规则，遇到依赖或冲突再扩展；类型不确定时保守读取受影响的安全、授权和验收规则。

## 不可省略的底线

- 保护用户和其他 Agent 的已有修改；只在授权范围内写入。
- 区分需求确认、实施授权、实现、主线集成和正式验收；不以测试、提交或合并推导未发生的状态。
- 执行改动直接相关的测试及项目强制门禁；保留失败事实，不降低门槛。
- 重要成果写回项目已有权威记录；PR、评审、CI 和合并状态优先引用 GitHub 实时事实，不为单纯补记重复提交。
- 简单可逆任务使用单 Agent；任何不确定状态如实标为未知。

## 普通 Bug 修复

按[任务分类与短路径](references/task-routing.md#普通-bug-修复短路径)执行。短路径省去与本次改动无关的历史审计、项目初始化和全量上下文扫描，但不省授权、受影响测试、必需 CI、适用评审或仓库保护。
