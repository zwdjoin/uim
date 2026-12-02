# UIM 领域模型与业务规则

本文整合已确认的方向和历史设计模型，明确标注每个概念来源。除了D1–D9所列方向，以下字段、枚举、状态机与调用约束都只是历史候选，不能直接冻结为契约。主要候选来源为 recovered UIM-SPEC-002..009、UIM-ARCH-001、UIM-CONTRACT-001；版本和摘要见同目录的SOURCE_DOCUMENT_MANIFEST.csv。

## 概念关系

```mermaid
erDiagram
  DEVICE ||--o{ DEVICE_INSTANCE : hosts
  DEVICE_INSTANCE ||--o{ CAPABILITY : reports
  CAPABILITY }o--|| PROVIDER : implemented_by
  DEVICE_INSTANCE ||--o{ RESOURCE : owns
  DEVICE_INSTANCE ||--|| ENERGY_LEDGER : accounts
  DEVICE_INSTANCE }o--o{ NEIGHBOR : observes
  NETWORK ||--o{ LINK : contains
  NETWORK ||--o{ ROUTE : learns_locally
  DEVICE_INSTANCE ||--o{ MESSAGE : sends_or_receives
  TASK_DEFINITION ||--o{ TASK_INSTANCE : instantiates
  TASK_INSTANCE }o--o{ IDENTITY : authorized_by
  TASK_INSTANCE }o--o{ RESOURCE_LEASE : reserves
  ENVIRONMENT ||--o{ OBSERVATION : produces
  SIMULATION_RUNTIME ||--o{ DEVICE_INSTANCE : hosts
```

该图是概念草图，不是数据库Schema或已批准ERD。Device表示物理/虚拟载体；Device Instance是一次运行中的隔离Context。模拟器可托管多个实例，但100个Mesh节点和100个符合要求的Device Core实例必须分别验证。

## 对象与边界

| 对象 | 候选含义 | 权威/拥有者原则 | 来源与状态 |
|---|---|---|---|
| Device | 设备主体及其稳定身份 | 身份绑定需由Identity/安全规则确定 | D2确认设备须报告真实能力；具体ID为CONTRACT草案 |
| Device Instance | 一个Core运行实例及私有状态 | 单实例状态不得经全局模拟器或其他设备直接修改 | D5方向已确认；状态字段及生命周期为ARCH/CONTRACT草案 |
| Capability | 可被设备提供和调用的能力，如温湿度、GPS、高程 | 实际存在由Provider/设备发现；管理配置不能冒充存在 | D2方向已确认；Manifest/Supported/Presents/Active/Quality细节为SPEC-002草案 |
| Provider | 为一种或多种Capability提供实际实现 | Core管理其注册、实例、初始化、失效/移除 | 来源为SPEC-002/ARCH/CONTRACT草案；产品registry尚未实现 |
| Resource | 可预留、消费或租用的设备资源 | 本地预留应原子化；跨设备租约需失败和补偿语义 | 来源SPEC-003/CONTRACT草案，全部待核验 |
| Energy | 实际物理能量及其来源、余额、消耗 | 同一次物理消耗只能进入权威账本一次；任务成本归因不能再扣一次物理能量 | 能源唯一扣账方向来自历史SPEC/ARCH草案，未形成冻结契约；S4 ledger仅实验 |
| Neighbor | 某设备在本地观测窗口内识别的邻接关系 | 节点本地状态，不等于全局真实拓扑 | SPEC-006及Mesh代码；仅仿真实验 |
| Network/Link | 节点间可用介质与链路状态 | 链路可断开、丢包或变化；全局拓扑不得作为Device Core决策oracle | 历史SPEC-006/ARCH草案和S2–S4 Mesh实验 |
| Route | 节点基于本地广告/邻居信息学习的下一跳或路径候选 | 由各节点的本地路由状态决定，期限/失效后重新发现 | SPEC-006 V0.1/V0.2均是草案；具体实验在S3/S4 |
| Message | 有源/目的/业务负载/身份/期限的逻辑消息 | Message、Packet、Operation、Task ID不能混为一谈 | SPEC-005/CONTRACT草案；Mesh Delivery是实验接口 |
| Task | 从模板实例化的受约束工作单元及依赖/预算/结果 | 执行必须通过身份授权与资源检查；未知结果不能推断为成功或停止 | D7确认MVP仅读/幂等/可合并；Task图/状态机为草案 |
| Identity | 设备或主体的身份及绑定 | 身份、授权、执行权、资源租约是不同检查对象 | SPEC-008/CONTRACT候选；产品身份系统未实现 |
| Authorization | 主体对能力/资源/任务/操作的许可 | 应在调用路径被验证，不能通过UI或Mesh状态绕过 | D6/D7确认方向；策略细节为未批准草案 |
| Environment | 仿真世界的真值/环境场/移动轨迹 | Device Core只能通过HAL/Provider取得观测，不得读Simulator真值 | D3/D5方向确认；模型与精度分级待评审 |
| Observation | 某时刻、来源和质量的测量 | 观测值不等于环境真值；需保留时间域、单位和质量 | 初始愿景含温湿度/GPS/海拔；统一表示为草案 |
| Simulation Runtime | C++17 DES及每设备运行托管器、虚拟时钟、HAL/故障/重放 | 管仿真事件而非成为设备业务逻辑；模拟/真实适配复用同一Core是方向 | D3–D5确认仿真优先/语言方向；详细API为ARCH-002草案 |

## 候选状态机

以下状态机描述只可当作“历史草案提出的模型”，不得直接实现为正式契约：

- Device Runtime生命周期：创建/初始化/运行/停止/销毁。具体失败回滚、重启及资源清理要求仍OPEN。
- Capability状态至少应区分设备支持、实际存在、当前可用、期望配置、当前激活和数据质量。该六维表述在SPEC-002/CONTRACT历史稿中出现，仍需原文与用户确认。
- Resource Lease：候选包含申请/持有/提交或释放/过期/撤销/失败；容量变化、租约过期但仍使用、远端不可达时的补偿规则OPEN。
- Message/Operation：链路确认、网络托管、设备投递、业务接受、执行结果、任务验证分层；超时后远端是否执行可能UNKNOWN。来源为历史消息/合同草案；仍非冻结规则。
- Route：本地发现、有效/过期、切换、失效后重发现；时钟、序列号及缓存上界尚未统一。
- Task：模板/实例/计划修订/工作单元/执行授权/结果与验证；MVP副作用种类和不确定结果处理尚待批准。
- Simulation Event：时间、优先级、delta/phase、稳定顺序、随机流和取消；同时间新增事件的因果闭包是已记录的OPEN冲突。

## 已确认规则与候选不变量

### 用户确认的规则方向

1. 产品能力驱动、设备为载体、网络用于连接（D1）。
2. 能力应由设备发现并上报（D2）。
3. 先仿真后硬件，C11 Core/C++17 Simulator/统一ABI/HAL（D3/D5）。
4. 无云自治仍受授权和资源预算约束（D6）。
5. MVP任务仅只读、幂等、可合并；不做真实不可逆操作（D7）。
6. MAEF独立，原始规范优先，重建规范需独立评审（D8/D9）。

### 历史候选中的设计不变量（尚未批准为冻结契约）

- Core不得依赖Simulator、宿主系统时钟、全局拓扑或世界真值。
- 单一Device Instance隔离状态，设备级单写者事件循环，有界资源。
- 设备Profile表达预期，Manifest表达观察到的能力；管理台不得将Desired写成Reported/Active。
- 能源物理扣账只有一个权威账本；预测/任务归因不得伪装物理实测。
- Message、Packet、Operation、Task、Identity、Authorization和Lease分别建模。
- 路由和邻居依据局部观测，分区时遵循任务许可和本地预算。
- 输入重放不触发真实副作用；Snapshot需要保存影响未来行为的完整状态。

来源缺失时这些细节仍为候选，不得以已有CONTEXT整理稿或测试fixture替代批准。

## 已知待决冲突/空白

以下均沿用 `engineering/CONTEXT_OPEN_ISSUES.md` 的OPEN状态：时间域与跨重启比较；事件同时间排序与delta因果闭包；能源计量等级与容量改变；空间坐标/高程/运动等级；消息确认与超时；活跃租约过期和资源释放证明；逻辑安全与真实密码安全范围；任务副作用/未知结果重分配；HAL所有权/异步完成/ABI；100节点场景定义；测试等级和原始TC映射；MAEF真实执行器接入；15份规范原文缺失。
