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
