# S4 部分实验检查点

准确被测提交：`e934d709fb8b44a4bb3345470d4541a879974f8a`。本次只验证恰 100 个独立 C11 Device Core 实例的确定性温度采样：基线 100 条；模拟 ID 50 离线后 99 条；再次运行逐设备结果一致。源码、独立测试及手写 Demo 黄金位于 `experiments/mvp-s4/`。

2026-12-01 本轮 `run2` 在 Debug、ASan、UBSan 三配置分别完成 CMake 配置、构建、CTest 和 Demo，全部命令退出 0；每配置 CTest 为 2/2，Demo 输出逐字为 `cores=100`、`baseline_samples=100`、`offline_samples=99`、`replay=match`。原始 stdout/stderr 保存于 `run2/`。ASan 使用 `detect_leaks=0`，未验证泄漏检测。

独立评审在初版发现构造期间 discover 失败可能漏 `deinit`；`e934d70` 已显式清理并重跑三配置。独立 Reviewer 对准确 `e934d70` 复审确认该问题关闭，部分实验无剩余评审阻断。固定 Runtime Provider 不能注入该失败，故此分支只由代码审查确认，未声称有自动化失败注入覆盖。

**范围限制：**本结果不验证 100 节点共网、多跳、通信统计、能耗统计或物理能量预算。S3 Mesh 仍限 10 节点；依据用户确认不修改 S3 `mesh.hpp`、`mesh.cpp`，S4 完整验收继续阻塞。正式 M0/M1 仍未通过；本检查点不是 ACCEPTED。
