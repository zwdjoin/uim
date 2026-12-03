# UIM 产品研发路线（候选）

本文根据确认的产品方向、当前代码和候选REQ制定。除D1–D9方向外，阶段细节、交付顺序与任务映射均需和维护者评审；不改变M0/M1门禁，也不表示任何批次获授权。当前缺少获批完整需求基线且M0/M1阻塞，因此表中没有可立即开工的产品批次；这是一条候选依赖图，不是调度队列。只有完成源规范/替代契约批准、门禁和正式任务授权，并补齐具体接口及可运行验收后，切片才可进入就绪状态。

## 研发前置：恢复可依赖的需求基线

1. 15份源规范的完整原文仍未取得。恢复包里的18份助手草案/重建稿均只作为历史候选保留。
2. 按SPEC逐份对照用户确认、版本差异、跨规范冲突及现有实现；原文无法恢复时，按D9由独立评审并经维护者批准明确替代范围。
3. 复核80项REQ与原始AC/INV/TC条款；当前80个TC均不可执行/NOT_RUN，不可先按现状宣称覆盖。
4. 处理已知候选Schema时间uint64越界、HAL/ABI/时间语义等P0问题；冻结Schema/ABI只能通过现有正式流程。

## 产品切片顺序

| 顺序 | 可交付切片 | 候选REQ/任务 | 前置与验收重点 |
|---|---|---|---|
| 1 | 单设备C11 Core生命周期与最小公共C ABI | REQ001–003、006（预算/释放/溢出局部条件）、078（Core源/C ABI可替换边界局部条件）；CORE-001/002、CT候选 | 独立C构建不依赖Simulator；实例隔离、错误、所有权和边界可测。REQ-004时间语义/REQ-005异步运行时不属本切片（后续CORE-006/CORE-007）；正式写集和契约批准后实施 |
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

## 并行边界

可并行只读恢复不同SPEC与测试设计；在契约确定前不要让并行Agent各自修改共享ABI、Schema或全局状态机。Environment几何模型可先独立做候选算法审查；CLI与Studio不应先于稳定运行API。主Agent负责集成与需求追溯。

## 下一项可评审的功能批次

建议维护者评审CORE-001最小Core生命周期切片，复用S1 C代码与组件测试作实验参考。当前正式任务写路径仍只有 `core/runtime/**`；本次候选的逐文件CR-M0-002扩权及CR-M0-006 L-A/L-B均待批准。后续按当前DAG推进：CORE-008 Provider Registry→CAP-001能力描述；SIM-001/002→SIM-003→SIM-004可在门禁满足后并行；HAL-001/002等待CORE-007及SIM-004；HAL-003 Virtual Discovery等待CORE-008及HAL-002；CAP-002自动发现→CAP-004 Manifest；CAP-003采样还等待CORE-006、HAL-005、RES-002及其Sensor/Energy前置。正式任务仍为CREATED/BLOCKED；本路线不批准开工、不更改门禁或任务状态。
