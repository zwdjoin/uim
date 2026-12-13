# SIM-002 Indexed Event Heap 验证记录

批准基线：PR #40 Head `17b68d7591b7f2cb0443a7fd9905d310ee3bebc4`；SIM-002 候选契约 SHA256 为 `0aafe282e48d8291b184fa4df31941bdff8b6201e0c07e2a7494d502bbe3e32e`。产品源提交 `02f067b62274ebb527d037d4243873784ee48cc4`。本结果仅记录实现和工程测试，不代表正式任务验收。

实现使用构造时固定容量的 slot、heap-index 与 free-slot 向量；操作不扩容。事件按 `(time_ns, delta_cycle, priority, scheduler_sequence)` 升序，数值较小的 priority 优先。Scheduler 负责生成 delta/sequence；Heap 只比较完整键。Token 由 slot/generation 标识，取消/弹出递增代次，最大代次退休而不回绕。原位重排替换键和 event key，不改变 token；错误句柄不改变状态。`peek` 为 O(1)，调度、重排、取消和弹出为 O(log N)。

验证在 GNU 14.2.0、CMake 4.5.1 下以 strict C++17 与 `-Wall -Wextra -Wpedantic -Werror` 运行。Debug、AddressSanitizer（Linux runtime 含 LeakSanitizer）及 UndefinedBehaviorSanitizer 三种配置完整构建，Core/ABI/Bootstrap/SIM-001/SIM-002 全仓 CTest 各 13/13 通过。独立技术评审通过；未发现阻断缺陷。原始 configure/build/test 日志及 SHA256 位于 `evidence/`，源代码摘要和测试命令环境记录在 `evidence/verification.json`。

正式任务 YAML、REQ/TC、依赖 DAG、GATE-M0 和 M0/M1 验收状态未修改；正式验收未授予。
