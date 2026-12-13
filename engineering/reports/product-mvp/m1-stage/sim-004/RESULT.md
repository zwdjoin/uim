# SIM-004 DES Loop 验证记录

批准基线：PR #40 Head `17b68d7591b7f2cb0443a7fd9905d310ee3bebc4`，契约 SHA256 `0aafe282e48d8291b184fa4df31941bdff8b6201e0c07e2a7494d502bbe3e32e`。产品源提交 `6a83d2515587fddd91d2d94584ecbb2d57468e9a`。本记录不代表正式任务验收。

DesLoop 持有固定容量的 Scheduler/Clock 组合，并通过访问器提供排程与只读时间。`run_until(end, max_events)` 先检查截止时间、时钟回退、过期事件和剩余预算；只推进到下一个到期时刻并同步分发，若终点前没有事件则推进到 `end`。预算为 0 或达到 N 时，下一事件仍留在队列。Dispatcher 失败时事件已消费、尝试计数增加、时钟停在该事件时刻，并返回且不自动重放。回调内新增的同刻事件进入 Scheduler 的下一因果 delta，未处理的当前 delta 先执行。递归 `run_until` 会被拒绝。实现不读取墙钟、不休眠、不创建 worker、不执行 Core Poll，也不做无界 drain。

GNU 14.2.0、CMake 4.5.1、strict C++17 与 `-Wall -Wextra -Wpedantic -Werror` 下，Debug、AddressSanitizer（Linux runtime 含 LeakSanitizer）、UndefinedBehaviorSanitizer 的全仓构建及 CTest 均 15/15 通过，包含 Core 回归、ABI、Bootstrap 与 SIM-001..004。独立技术评审 PASS。原始 configure/build/test 日志及 SHA256 在 `evidence/`，源码摘要见 `evidence/verification.json`。

该切片证明 DES 调度与虚拟时间闭环，不代表 C Core Host 集成或 100-Core 验收。正式任务、REQ/TC、DAG、GATE-M0、M0/M1 验收状态均未修改；正式验收未授予。
