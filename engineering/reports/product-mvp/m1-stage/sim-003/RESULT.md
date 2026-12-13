# SIM-003 Event Scheduler 验证记录

批准基线：PR #40 Head `17b68d7591b7f2cb0443a7fd9905d310ee3bebc4`，候选契约 SHA256 `0aafe282e48d8291b184fa4df31941bdff8b6201e0c07e2a7494d502bbe3e32e`。产品源提交 `a2273b129aa4471f6b2933fc6c1772020e0efb02`。本记录不代表正式任务验收。

EventScheduler 借用不可移动 VirtualClock，并拥有固定容量 IndexedEventHeap；它只接受单一绑定时间域中的裸 `uint64_t` 纳秒，跨 epoch 使用属于调用方前置条件，不做运行时检测。Scheduler 不推进时钟、不执行回调。对 now 的首次 schedule 为 delta 0；事件弹出后同 timestamp 的新 schedule/reschedule 进入 `last_processed_delta+1`，确保未处理的当前 delta 事件先完成。未来事件 delta 从 0 开始。排序由 `(time_ns, delta_cycle, priority, scheduler_sequence)` 升序决定，较小 priority 先执行，同键按唯一 sequence FIFO。

过去 deadline、delta/sequence 耗尽、容量满、陈旧 token 等失败不会改变旧事件或输出；失败 schedule 不消耗 sequence。最大 sequence 允许使用一次，之后拒绝且不回绕。`next_deadline` 只读，调用方可检测 `< now` 的 stale deadline 并显式取消恢复；`pop_next_due` 仅在 deadline 不晚于当前 Clock 时弹出。

GNU 14.2.0、CMake 4.5.1、strict C++17 与 `-Wall -Wextra -Wpedantic -Werror` 下，Debug、AddressSanitizer（Linux runtime 含 LeakSanitizer）、UndefinedBehaviorSanitizer 全仓构建及 CTest 均 14/14 通过，覆盖 Core 回归、ABI、Bootstrap 与 SIM-001..003。独立技术评审 PASS。原始 configure/build/test 日志及 SHA256 在 `evidence/`；测试源文件摘要见 `evidence/verification.json`。

未修改正式任务、REQ/TC、DAG、GATE-M0 或 M0/M1 验收状态；正式验收未授予。
