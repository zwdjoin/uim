# 测试与正式验收知识

## 测试层次

1. **接口/组件测试：**C ABI边界、状态转换、错误码、内存所有权、输入边界、确定性数据类型。
2. **模块集成：**一个真实Core实例接入Host/Virtual HAL/Provider；之后扩展多实例、消息、资源和环境。
3. **场景测试：**明确初始化拓扑、时钟、种子、设备模型、故障注入、负载及测量口径；每条关键结果从实际收件箱/设备状态计算。
4. **系统/回归：**从固定输入重放完整场景，比较实际结果；对快照/恢复另行验证状态续跑和副作用不重复。
5. **安全负例：**无身份、无授权、租约失效、越权Provider、重放消息、超时未知结果、离线撤销和测试/生产信任域隔离。
6. **平台/性能：**以明确硬件/编译器/构建配置重复测量；不得用仿真时钟结果替代真实功耗或性能SLO。

## 需求追踪

当前权威候选入口：`registry/requirements.yaml`、`engineering/traceability/source_traceability.csv`、`engineering/traceability/matrix.csv`。这些文件记录80项候选REQ/TC关系，但原始条款仍UNVERIFIED。M0_AUDIT_REPORT记录TC-CAND-001..080全NOT_RUN、executable=false、expected=null。不能因为CTest名称相似就把候选TC标成通过。

测试证据应关联确切提交、命令、构建类型、实际退出码、原始输出、输入参数和重放差异；独立评审与正式验收分别留证。项目的MAEF authority和门禁仍有效；严禁伪造revision/lease/fencing或手工签发ACCEPTED。

## 实验测试与产品验收分开

S1 component/boundary/CLI，S2/S3 Mesh tests，S4 routing/energy/sleep/partition/multi-bridge CTest及其JSON报告，证明特定实验实现及输入。它们不能自动覆盖原始产品要求、稳定公开API、真实HAL、安全、持久化或M0/M1验收。

## 当前状态

M0历史结论为M0_AUDITED_NOT_ACCEPTED；project仍bootstrap_candidate，baseline approved=false，MAEF adapter unverified。15份规范原文缺失/未批准。M0/M1质量门禁保持BLOCKED。已有实验CI绿色只记为实验层证据。

## CORE-001 产品证据与 M1 增量验收

PR #29 已合并到 main `f5c046a48bae3d48ef7da9cf5bd72b0b80a8e9d3`。产品测试入口为 `tests/core/` 的 core_lifecycle/core_abi_c/core_abi_cpp，实际运行 `core/runtime/device.c`，与 S1–S4 实验分开。PR #29 记录本地 Linux/GCC strict、ASan/LeakSanitizer、UBSan 三套完整 CTest 各5/5；bootstrap 包含现有C/C++探针。历史日志仅证明其绑定提交，不自动证明未来代码。

C2 init失败、C5 FAILED清理/重建、C6-init-failure仍为 N/A：最小生命周期没有真实 init 资源和失败源；不得为满足测例新增无用途分配。当前双实例测试在 A 销毁后验证 B 仍 RUNNING；与候选 C1 的 B STOPPED 表述应在具体测试补强批准时对齐，不静默降低断言。下一批准备同 allocator/context 重建、恰好预算及少1字节、NULL负例、错位分配配对回收和 B 运行时 A 创建失败；产品测试文件在具体写权批准前不修改。

M1 已专项批准把产品 Core 加入现有 ASan/UBSan CI，但实际通过仍须绑定最新 Head；产品与 Mesh 结果分开，检查产品测试非空收集，sanitizer 必须真实作用于 Core 编译和链接且失败使作业失败。新增CI不替代完整 M0/M1。测试设计、代码存在、可执行、实际运行结果逐项记录；TC-CAND 状态不因组件测试同名或关联而自动改变。

阶段授权支持原生 Codex L-A 例外，不伪造 Runner/revision/lease/fencing；L-B 仍核验直接契约及逐文件写集，L-C 保持正式验收权威。
