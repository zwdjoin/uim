# UIM 产品研发路线（候选）

本路线依据确认方向、当前产品与实验代码和正式任务 DAG。CORE-001 已通过 PR #29 合并；当前最新 main 为 PR #30 合并提交 `99b9583be7cfa30ab98e46e0fcd980cee85ead95`。本轮 M1 阶段授权允许持续推进单设备业务闭环，具体权限、期限和复评计数见 `engineering/recovery/product-mvp/AUTHORIZATION.json#m1_stage`。阶段授权不等于全部公共契约或全部产品写集获批，正式任务/门禁状态仍由原权威机制管理。

## 当前直接前置

18份历史正文已经归档，CORE-001 直接依赖的五份候选已有局部批准；复用这些成果，不再将全量历史恢复作为统一开工条件。后续切片按 CR-M0-006 L-B 核对来源、版本/摘要、直接需求、契约、精确写集和可验证验收；原文无法恢复的替代按 D9 评审批准。正式 source_manifest、80项候选 REQ/TC状态与完整 M0/M1/L-C保持。

CORE-002 私有有界内存契约、八个准确产品路径及 CORE-001 测试补强已针对候选摘要单独批准；当前正在 `feature/core-002-bounded-pools` 上实现和验证。Runtime、时间域/DES、Provider/HAL 与安全等后续公共契约仍未批准，只阻塞依赖它们的切片。

## M1 两条并行依赖链

下列顺序逐项来自 `engineering/tasks/M1/*.yaml`；所有 GATE-M0 依赖保留，通过有效阶段 L-A/L-B 记录限定开工例外，不删除正式依赖。

|链路|依赖顺序|最小可运行验收|
|---|---|---|
|内存及运行时|CORE-001→CORE-002→CORE-003/004；CORE-004→005；CORE-003+004→006；CORE-005+006→007|内存N/N+1、代次拒绝、有界队列、Timer/Operation终态与Poll唤醒，逐片独立验证|
|Provider基础|CORE-001+003→CORE-008→CAP-001|可注册/移除的Provider及能力实例，不假定发现HAL已完成|
|Simulator|SIM-001+002→003→004；SIM-005独立；SIM-006等待003|虚拟时间、稳定事件顺序、取消、零时间循环保护、独立随机流及模型注册|
|Host及发现|CORE-007+SIM-004→HAL-001/002；CORE-008+HAL-002→HAL-003；CAP-001+HAL-003→CAP-002→CAP-004|真实C11 Core经Host推进，由Provider实际发现并报告Manifest|
|资源能源|CORE-002→RES-001；RES-001+CORE-005→RES-002；SIM-004→ENE-001→ENE-002；ENE-002+HAL-002→HAL-004|原子预留/租约、唯一能源扣账、耗尽与停止证据|
|环境采样|SIM-006→WORLD-001→WORLD-002；WORLD-002+SIM-005+ENE-001→SENSOR-001；SENSOR-001+HAL-002→HAL-005；CAP-002+CORE-006+HAL-005+RES-002→CAP-003|Core只得到观测值，采样具有时间/质量/资源与能源记录|
|单设备集成|SIM-004→CLI-001；CAP-003/004+HAL-001/004+CLI-001→TEST-003|创建→发现→预留→温度采样→报告→安全停止；不冒充完整M1门禁|

当前先交付 CORE-002 固定容量池与 CORE-001 生命周期补强，随后依真实任务 DAG 评估下一项已批准且可执行的切片；并行准备的 Runtime/DES/Provider 契约不会自动获得实现权限。每批精确写集与产品验收独立绑定，PR交付后核对阶段权限再选择下一项。

## 产品切片顺序

| 顺序 | 可交付切片 | 候选REQ/任务 | 前置与验收重点 |
|---|---|---|---|
| 1 | 已合并CORE-001生命周期；CORE-002有界池及生命周期测试补强已获具体L-B，当前分支实现/验证中 | REQ001–003、006（预算/释放/溢出局部条件）、078（Core源/C ABI可替换边界局部条件）；CORE-001/002、CT候选 | 独立C构建不依赖Simulator；实例隔离、错误、所有权和边界可测。REQ-004时间语义/REQ-005异步运行时不属本切片（后续CORE-006/CORE-007）；CORE-002尚未合入main，合入后根据真实任务DAG选择下一项获批切片 |
| 2 | Core Provider Registry 与能力描述基础 | REQ008/014；CORE-008、CAP-001 | CORE-008依赖CORE-001/003；CAP-001依赖CORE-008。REQ-010 Manifest 属 CAP-004，依赖CAP-002自动发现。先实现可管理的Provider及能力实例描述，不把运行时发现或Virtual HAL假定为已完成 |
| 3 | Simulator内核与Runtime Host/Clock HAL | REQ061–066；SIM-001…006、CORE-007、HAL-001/002 | SIM-001/002→SIM-003→SIM-004；SIM-005随机流及SIM-006模型注册按其DAG推进。HAL-001 Clock/Timer与HAL-002 Runtime Host均依赖CORE-007和SIM-004。Simulator内核在门禁满足后可与Core链并行；Host不得绕过其DAG依赖 |
| 4 | Virtual Discovery、自动发现与Manifest | REQ007/010；HAL-003、CAP-001/002/004 | HAL-003 Virtual Discovery依赖CORE-008与HAL-002；CAP-002自动发现依赖CAP-001及HAL-003；CAP-004 Manifest依赖CAP-002。Manifest不等于Desired |
| 5 | Environment/Observation与一个虚拟Sensor | REQ024–030；WORLD/SENSOR | 坐标系/高程/真值隔离经审批；先交一个可复现环境采样纵向切片，再扩移动/索引；这为虚拟Sensor及后续Capability采样提供输入 |
| 6 | Resource reservation与唯一Energy ledger | REQ016–023；RES/ENE/HAL | 资源/能源契约和过期补偿先定；原子预留、账本单扣、耗尽和容量变化负例；RES-002是后续能力采样的前置 |
| 7 | Provider驱动的能力执行/采样 | CORE-006、HAL-005、SENSOR-001、RES-002、CAP-003；正式REQ映射待任务定义核实 | CAP-003依赖CAP-002、CORE-006、HAL-005、RES-002；HAL-005依赖SENSOR-001与HAL-002；SENSOR-001依赖WORLD-002、SIM-005、ENE-001；RES-002依赖RES-001和CORE-005。复用S1温度Provider原型；先满足环境、能源和资源前置。CAP-003当前未登记requirement_refs，不在路线图中臆造正式REQ映射 |
| 8 | Identity binding、Trust与Messaging基础 | REQ031–036、055–057、059；MSG/SEC/Identity | REQ-055主体身份绑定先于认证、授权及消息主体关联；先处理Message/Operation ID、TTL、确认及UNKNOWN结果语义。REQ-058/060的执行权与未知结果重试约束在后续Task切片验收；用S2/S3作实验对照，不升格实验代码 |
| 9 | 产品Neighbor/Routing/Partition | REQ037–045；NET/RADIO/FAULT | 依赖产品Messaging、HAL、Energy及路由所需的最小身份/权限判定接口；Gate-M3依赖M3 Network任务。复用S3/S4场景，分阶段从小拓扑扩展到100节点 |
| 10 | 基础持久化存储与Outbox | REQ069；STO-001/002/003 | STO-001→STO-002(Storage HAL，映射REQ-069)→STO-003；GATE-M3依赖三个Storage任务，因此这是后续M4 Task切片的显式前置，不可排在其后 |
| 11 | Distributed Task与受限协作 | REQ046–054、058、060；TASK/COLLAB | REQ-046–050是任务模板、能力选择、任务资源预算、工作单元依赖及分布式协商；REQ-051–054是执行权验证、安全重分配、结果验证与无云局部自治；REQ-058/060对应真实执行和未知结果安全重试约束。相关任务依赖GATE-M3，故M3网络、环境、传感和存储前置须先完成；默认只读/幂等/可合并 |
| 12 | 快照、输入回放和实验指标 | REQ070–074；SNAP/REPLAY/EXP | 在基础持久化之后另行定义快照完整性、输入日志、恢复一致性、确定性与指标断言；本路线不臆定尚未映射的具体任务状态 |
| 13 | CLI与Studio实验操作闭环 | REQ075–080；CLI/STUDIO/CODEC/TEST | 稳定Scenario/API/result/evidence schema；CLI先覆盖自动验收；Studio显示权威状态且不虚报成功 |

## 并行边界与下一切片

Core与Simulator可按上方独立链并行，但具体实现必须已有L-B契约/写集。共享公共ABI、Schema及全局状态机由主Agent协调，重大变化集中评审；不允许并行Agent自行冻结。Provider Registry可早于Host，自动发现必须等待Host/Virtual Discovery；CLI/Studio不提前虚构运行状态。

当前执行 CORE-002 有界池与 CORE-001 边界测试补强；本批 PR 交付后按真实 M1 DAG 与剩余直接依赖选择下一项。后续公共契约及写集仍须逐片取得L-B；不继承本批批准。阶段到期、撤销或六个实际产品PR交付触发复评，不自动续期；纯知识/CI不计入产品PR数。
