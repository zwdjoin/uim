# 分布式任务管理验证

- 产品实现提交：`24a5c1e`（`feat(core): add bounded task lifecycle`）。
- 验证类型：本地工程测试；不是 MAEF Runner 证据，也不是正式任务执行或正式验收。
- 平台：Linux x86_64；严格 C11/C++17，关闭语言扩展。
- macOS：延期验证 Backlog，未执行、未通过。

## 产品行为

- 新增独立版本化 C ABI 和 Core-owned 固定容量任务表。Task ID 使用独立全局 domain 与单调序号；Capability ID 和 Operation ID 保持各自类型与来源。
- 任务描述在提交时复制并受配置上限约束。Task 先处于 QUEUED；本地派发按真实 Capability Registry 顺序匹配所需 Capability kind 和 Operation kind，然后创建既有 Provider Operation。没有匹配项时任务保持 QUEUED。
- 状态覆盖 QUEUED、SUBMITTED、RUNNING、CANCEL_REQUESTED、OUTCOME_UNKNOWN、SUCCEEDED、FAILED、CANCELLED 和 EXPIRED。`state_version` 从 1 开始，在状态变化首次被查询观察到时递增，不回绕。
- 可选截止时间必须匹配 Runtime 的 clock domain/epoch 且 uncertainty 为零；使用既有 Timer 和有界 Event Queue。未派发任务到期为 EXPIRED；未交付 Operation 到期后取消并保留 Completion；运行中的任务到期为 UNKNOWN，不自动重试，也不释放资源。晚到的确定结果仍可完成并消费。
- 结果仍由既有有序 Completion queue 持有。Task 只有在从未派发，或终态 Completion 已被消费后才能释放；UNKNOWN 不能释放。
- 本切片提供明确的本地派发原语，不实现设备选择或分布式任务分配；后者属于本阶段下一功能。

## 验证

此提交对应的全仓 CTest 均为 57/57 通过：

- Debug/bootstrap：57/57。
- ASan/LSan：57/57。
- UBSan：57/57。
- C/C++ 公共 ABI 布局与头文件编译通过。
- 专项测试覆盖容量边界、描述复制、foreign Task ID、Capability 不匹配、成功/失败/取消、结果缓冲区重试、任务到期、UNKNOWN 与晚到结果、completion 保留/消费、Runtime 关闭，以及 Task Timer 与周期 Provider Source 定时事件混排。
- 独立只读技术评审：无阻断。评审未运行测试。

原始构建和 CTest 日志及 SHA256 见 `*-build.log`、`*-ctest.log` 与 `sha256sums.txt`。GitHub CI 尚需在产品 PR 精确 Head 上完成。PR 合并后本地阶段产品计数将从 2/5 更新为 3/5；不改变正式 GATE、DAG、REQ/TC、任务状态和 M0/M1 验收。
