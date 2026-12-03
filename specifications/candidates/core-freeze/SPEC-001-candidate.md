# SPEC-001 候选：产品基础目标与边界

状态：重建候选；维护者已批准按 D9 采用重建路径，并批准本版本作为 CORE-001 直接依赖。来源类型：`RECONSTRUCTED`，不是历史原文，禁止登记为 `FULL_ORIGINAL`。该批准仅覆盖 CORE-001，不代表完整 SPEC-001 全文冻结。来源包括已恢复历史设计资料、D1–D9 确认及 2026-12-03 维护者决议；原件与差异索引保留于 history。决议记录：[维护者技术决议](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-device-core-maintainer-decision) 与 [CORE-001 批准记录](../../../engineering/knowledge/history/UIM-historical-decisions-and-user-confirmations.md#2026-12-03-core-001-batch-authorization)。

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

## 本次重建替代范围与摘要

重建范围限于形成可用的总体产品目标、核心边界及与首批 Core 有关的架构原则：能力驱动/低功耗/分布式自治/硬件无关；真实设备发现并报告实际能力；C11 Core、统一 C ABI、HAL 与 C++17 Simulator 分层；Simulator 优先及 100 个真实 Core 实例的 0.1 目标；云断开时受授权和预算约束的局部自治；MVP 只读、幂等、可合并的操作边界；MAEF 独立；原文优先、缺失时按 D9 重建。

本候选不声称重建未知的量化阈值、硬件 profile、网络/Provider 协议、安全算法或完整产品验收。每项条文仍需关联可恢复原文或确认来源、摘要及差异；无法溯源的条文需标为候选推导。维护者批准的是此准确版本作为 CORE-001 直接依赖，不代表 SPEC-001 全文冻结；source_manifest 的原文缺失状态不得伪装为 FULL_ORIGINAL。

## 验收方向

Core 在不依赖 C++ runtime 或特定 OS API 的 C11 构建中可独立编译；两个实例的可变状态不互相污染；HAL 替换不要求更改 Core 业务逻辑；Simulator 与真实目标共享同一 Core 接口。具体平台矩阵和性能阈值待维护者批准。

## 待确认

发现机制的具体实现协议、设备 profile、量化资源阈值与合规边界仍按专项规范评审；已确认的真实设备发现并上报方向不在待决项内。本候选不取代 SPEC-003…009，也不把愿景陈述自动转成正式需求。
