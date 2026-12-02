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
| 1 | 单设备C11 Core生命周期及虚拟Host测试 | REQ001–006、078；CORE-001/002、CT候选 | 批准/恢复最小Core契约；独立C构建不依赖Simulator；实例隔离、错误、所有权和边界可测 |
| 2 | 一个真实Provider驱动的能力发现/采样闭环 | REQ007/008/010及首个传感器需求；CAP/Core候选 | 复用S1温度Provider原型但迁入正式层；测试重复ID、失败、空能力、动态状态；Manifest不等于Desired |
| 3 | Virtual Clock与基础DES托管多个真实Core实例 | REQ004/005、061/062/064–066；SIM/HAL | 稳定Core/HAL接口；验证时间域、事件排序、多个独立Context；100实例目标单独定义 |
| 4 | Environment/Observation与一个虚拟Sensor | REQ024–030；WORLD/SENSOR | 坐标/高程/真值隔离经审批；先交一个可复现环境采样纵向切片，再扩移动/索引 |
| 5 | Resource reservation与唯一Energy ledger | REQ016–023；RES/ENE/HAL | 资源/能源契约和过期补偿先定；原子预留、账本单扣、耗尽和容量变化负例 |
| 6 | Identity/Trust最小身份基础与Messaging API/Virtual Link | REQ031–036、046–050；MSG/identity foundation | 身份主体/消息关联与信任根契约必须先于产品消息；先恢复/批准身份和Message/Operation ID、TTL、确认/UNKNOWN语义，再定义实现路径。用S2/S3作实验对照，不升格实验代码 |
| 7 | 产品Neighbor/Routing/Partition | REQ037–045；NET/RADIO/FAULT | 依赖产品Messaging、HAL、Energy及路由所需的最小身份/权限判定接口；任务级授权策略不作为先决条件。复用S3/S4场景做golden tests，分阶段从小拓扑扩展到100节点 |
| 8 | Authorization策略与受限Task协作 | REQ051–060；TASK/SEC/COLLAB | 依赖已批准的Identity/Trust、产品Message和Resource；默认只读/幂等/可合并，验证拒绝路径和未知结果 |
| 9 | 持久化、快照、输入回放和实验指标 | REQ069–074；STO/SNAP/REPLAY/EXP | Core/Scheduler状态可序列化；对未来相关状态做恢复一致性及无副作用回放测试 |
| 10 | CLI与Studio实验操作闭环 | REQ075–080；CLI/STUDIO/CODEC/TEST | 稳定Scenario/API/result/evidence schema；CLI先覆盖自动验收；Studio显示权威状态且不虚报成功 |

## 并行边界

可并行只读恢复不同SPEC与测试设计；在契约确定前不要让并行Agent各自修改共享ABI、Schema或全局状态机。Environment几何模型可先独立做候选算法审查；CLI与Studio不应先于稳定运行API。主Agent负责集成与需求追溯。

## 下一项可评审的功能批次

建议维护者评审REQ001/003/006的最小Core实例创建、隔离和销毁切片，复用S1 C代码与组件测试作实验参考。目标范围候选为 `core/runtime/**`，但公共C API、对象布局和错误语义尚无已批准契约；暂不编造函数签名、测试命令或阈值。进入可执行任务前需：恢复/批准源规范或D9替代契约，完成M0前置与正式任务授权，细化允许路径/API/错误清理/可执行独立C测试及验收证据，并由独立评审核对。此建议不是现行批次授权，也不修改任务状态。当前结论：无就绪产品批次。
