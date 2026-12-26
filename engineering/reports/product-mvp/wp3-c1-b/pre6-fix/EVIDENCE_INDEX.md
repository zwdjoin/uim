# 证据索引

- [根因](ROOT_CAUSE.md)、[设计](FIX_DESIGN.md)、[实施](IMPLEMENTATION_RESULT.md)
- [专项测试](TEST_RESULTS.md)、[回归](REGRESSION_RESULTS.md)、[独立 Review](REVIEW.md)
- evidence/before.uart.log 和 after.uart.log 保存实际固件输出。对应 build、Robot 日志记录构建及采集过程。
- evidence/initial/ 为较早的 18 项测试。首次捕获已应用补丁，不能用作未修复基线。最终 before 来自独立还原并核对 SHA-256 的源码副本。
- evidence/regression-commands.log 保存本次命令记录。host、nrf、ipv6、ancillary、radio 日志分别对应回归结果。
- evidence/versions.log 和 base-head.log 保存版本及基线。原诊断提交 8d64689798660c7d817083bb5189f39949e9f79d 可通过 Git 对象读取，原诊断工作树未修改。
- SHA256SUMS 覆盖本目录其他文件。PRE10 保持 BLOCKED，等待成功 ACK 与 FRAGN 重组证据。
