# SPEC-002 候选：设备与能力描述（Core 首片相关）

状态：版本整合候选；维护者已批准自动发现方向、四维模型和本版本在 CORE-001 直接依赖范围内的使用。SPEC-002 全文仍未整体冻结。基础：历史 `UIM-SPEC-002-v0-1-0-22a5f544.md`；补充：`UIM-SPEC-002-auto-discovery-amendment-0210b08a.md`。补充的纳入依据为 2026-12-03 维护者决议及 D2 用户确认；历史原件继续保留。

## 合并规则

保留 v0.1 中 Device/Capability 身份、描述及生命周期基础；按补充逐项加入自动发现与报告语义。补充不得抹除基础模型。历史第 89–109 行确立四个独立能力维度及职责，须保留 Supported、Available、Desired、Active，不能把 profile/configured 合并成其中任一状态。GPS 示例是能力 Active（正在搜索）但 Available=false（未定位），不是说扫描/发现本身就是 Active。CORE-001 批准的操作类别验收见下文；完整 SPEC-002 其他条款后续逐条整合和审批。

## 候选语义

- `supported`：驱动/软件/硬件探测到设备具备的能力。
- `available`：设备实时检测得到的当前可用能力。
- `desired`：云端或本地策略希望启用/配置的能力。profile/configuration 是期望策略的来源，不等于设备支持或实际可用。
- `active`：设备运行时已启用并运行的能力。
- `discovered`：本地 discovery engine 发现的描述/变化，是能力信息的来源事件，不是四个能力状态之一。
- `reported`：reporter 将设备观测到的实际状态及变化同步到本地 registry 的消费者/其他节点/云端；报告是观测投影及传输记录，不替代设备实况。

四个能力维度互相独立，discovery/reporting 不能将其折叠为 `enabled`。GPS 可 supported=true、desired=true、active=true（正在搜索），但 available=false（无有效定位）。能力记录最少需关联设备身份、能力类型/版本、来源和状态；时间戳、错误细节及增量更新格式沿用原文待整合，不在此凭空定型。

### 操作前置条件（首批语义边界）

`available=false` 只说明当前不能提供相应服务，不是对所有操作的统一拒绝。操作类别分别判断：

|操作|最小前置条件|available=false 时的候选行为|
|---|---|---|
|查询状态/身份|设备/能力句柄有效，查询权限（如适用）满足|允许查询；返回真实状态及错误/新鲜度信息|
|启动/能力控制|supported=true、状态允许该转换、策略/权限满足；不要求当前服务已 available|可允许启动发现/定位等使能力变为 active 的操作；拒绝须基于具体状态或策略理由|
|停止/安全控制|supported=true 且操作目标身份有效；必须允许满足安全策略的停止|不得因 unavailable 一概拒绝停止；已停止可按契约幂等返回|
|读取能力数据|supported=true、active/数据源状态满足该数据操作条件，数据有效且满足质量/新鲜度要求|拒绝有效数据读取并返回 UNAVAILABLE/等价结果，不得伪造值|

表中权限措辞不定义授权协议或安全接口。错误码和幂等细节待相应契约批准；四类操作不得混为统一 `if !available then reject` 规则。

## Core 首片范围

D2 已确认产品方向：真实设备自动发现实际能力并上报。历史 amendment 0210b08a 提出的 Capability Discovery Engine、Local Capability Registry、Capability Reporter 是候选实现拆分，不是已单独批准的模块边界。首批 Core 仅提出适配边界供评审，不在本稿规定具体 discovery 协议/传输、网络重试或权限方案；这些机制及 profile 映射由后续 Provider/HAL/Network 规范确定。

## 验收方向

1. 对同一设备分别注入配置、发现、报告和运行状态，验证状态不混淆。
2. 对 `available=false` 的能力按操作类别验证：状态查询可返回真实 unavailable 状态；满足支持/状态/策略前置条件的发现或启动、停止操作不得仅因 unavailable 被拒绝；有效数据读取在数据不可用时必须拒绝并返回 UNAVAILABLE/等价错误，不得伪造数据。
3. active scan 无 GPS fix 时不得报告 GPS position available。
4. 重复发现更新同一身份条目而不生成重复实例；身份键和冲突处理需维护者批准。

## 待决

身份键、能力版本兼容、撤销/过期、上报可信度、并发变化、错误传播和 wire schema 均须结合原文及后续规范评审。本候选未定义新的设备发现协议。
