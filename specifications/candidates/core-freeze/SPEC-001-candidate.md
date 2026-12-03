# SPEC-001 候选：产品基础目标与边界

状态：重建候选；未批准、未冻结。来源类型：D9 重建，不是历史原文。历史归档 `specifications/history/recovered-chat-drafts/UIM-SPEC-001-chat-response-RECONSTRUCTED.md` 仅为重建消息。决策边界：[D1–D9 用户确认](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md)。

## 目标

UIM 的已确认定位是能力驱动、低功耗、分布式自治、硬件无关的设备运行基础。它面向无人机集群及其他小型无人设备，在统一模型中描述和组合设备能力，并先以仿真验证可适配不同硬件的软件模型。设备应发现自身真实能力并上报，管理平台配置不能代替真实发现。

## 边界

1. Device Core 以可移植 C11 实现；C ABI 是语言互操作边界。
2. HAL 将 Core 与操作系统、芯片和外设隔离；Provider 实现或适配具体能力，Capability Registry 管理能力实例发现和生命周期。
3. Simulator 优先用于确定性、可重复、无需真实硬件的开发与验收；它不得成为 Core 对宿主系统的隐式依赖。
4. 产品模型至少区分 Device、Capability、Resource、Network、Task、Security、Space/Environment。各模型关系按正式领域模型定义，本候选不擅自增加字段或新产品功能。
5. Simulator 0.1 的已确认规模目标是在仿真中运行 100 个真实 Device Core 实例；这不是 100 个 Mesh 节点指标，也不自动成为 CORE-001 单批验收门槛。
6. Device Core 为 C11，Simulator 为 C++17，通过统一 C ABI 与 HAL 衔接。
7. 云断开时，仅允许设备在既有授权与本地资源预算内自治运行。
8. MVP 任务只允许只读、幂等、可合并操作，暂不开放真实不可逆执行。
9. MAEF 保持独立；UIM 不重复实现通用研发框架。
10. 原始规范优先；原文缺失时，重建替代规范需独立评审。D1–D9 仅是方向确认，不等于完整规范、80 项需求批准或 M0 验收。

## 验收方向

Core 在不依赖 C++ runtime 或特定 OS API 的 C11 构建中可独立编译；两个实例的可变状态不互相污染；HAL 替换不要求更改 Core 业务逻辑；Simulator 与真实目标共享同一 Core 接口。具体平台矩阵和性能阈值待维护者批准。

## 待确认

发现机制的具体实现协议、设备 profile、量化资源阈值与合规边界仍按专项规范评审；已确认的真实设备发现并上报方向不在待决项内。本候选不取代 SPEC-003…009，也不把愿景陈述自动转成正式需求。
