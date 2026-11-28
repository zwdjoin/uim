# UIM 项目上下文 / Context Transfer V0.1.0
状态：迁移整理稿，非原始规范，非冻结基线。阅读本文件后仍须查阅原文。

## 目标与边界
Universal Interconnected Mesh：以能力为中心、设备为载体、网络为连接基础的分布式自治系统。低功耗、大规模、硬件无关、自动发现设备真实能力并上报；云端断开时在权限及资源预算内自治。采用局部有界网络及区域骨干，不承诺无限物理容量。先仿真后硬件，同一真实核心可适配传感器、无人车、无人机等。

## 不可丢失的设计意图
- C11 Device Core，每设备独立上下文，单写者，有界资源，C ABI；C++17 DES，Virtual HAL/Provider 注入。Core 不依赖 Simulator、宿主时钟、全局拓扑和世界真值。
- 自动发现能力不是管理台预设；Profile 是预期，Manifest 是事实。Supported/Present/Available/Desired/Active/DataQuality 独立。
- 本地资源原子预留，远端采用有界租约、协调及补偿；实际物理能耗只扣一次，任务归因不是第二次扣款。
- 消息、请求、业务操作身份独立；链路确认、托管、投递、业务接受、执行结果、任务验证不能混同。超时不证明远端停止。
- 自治组网及参考按需路由使用局部观测；代理缓存受容量与期限约束；网络分区中按授权及预算继续安全任务。
- 任务模板分解、能力匹配、执行权、结果验证；MVP只读、幂等、可合并任务，不开放真实排他/不可逆执行。
- 身份、访问授权、执行权、资源租约、本地安全保护分别检查；测试域隔离，不以逻辑安全证明生产安全。
- DES事件驱动，稳定排序、独立RNG、能源整数积分、三维环境及观测；快照显式序列化并保存所有未来相关状态；输入回放不触发真实效果。
- Studio 显示权威状态，不自行模拟业务成功。CLI 是验收入口。
- MAEF 管工程，UIM 管产品，不重复构造调度器。Git保存设计、代码和任务定义；工程状态、租约、日志由框架持久化，验收基于真实证据。

## 交付路线
M0 归档/契约冻结/框架兼容；M1 1节点；M2 2节点远程调用；M3 10节点多跳；M4 100节点业务；M5 快照/回放/Studio/发布。1000、10000节点和真实硬件、ns-3/Gazebo为后续。四模板候选60固定/20移动/18路由/2网关，3600秒场景尚待校准。80项需求和171项任务为候选，不能宣称完整覆盖。

## 阅读顺序
HANDOVER.md → engineering/source_manifest.yaml → specifications/history/INDEX.md → engineering/decisions/context_decisions.yaml → engineering/CONTEXT_OPEN_ISSUES.md → engineering/traceability/source_traceability.csv → AGENTS.md / START_CODEX.md。原始规范优先于本整理稿；发生冲突必须审批，不静默选择。
