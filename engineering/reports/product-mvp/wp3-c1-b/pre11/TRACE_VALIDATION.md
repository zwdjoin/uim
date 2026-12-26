# Trace Validation

最终 56/512/1080 B 三组 `verify_capture.py` 结果均为 `observed_trace_complete=true`，即 3/3 ring boundaries、sequence、dropped counters、节点 RADIO metadata 和可见 fragment/MAC 关联完整。这个指标只表示观测记录完整；并不要求 ACK 成功，也不意味着无线流程成功。

- Ring capacities：Core 64、fragment 64、RADIO 128。
- 最终各节点峰值/记录数：RADIO 56 B A/B 62/59，512 B 57/53，1080 B 59/50；所有 dropped=0。Core 56 B 两节点 peak=5；512/1080 发送端 peak=2、未触发 Core receive/deliver。Fragment ring 最多 1 条，接收端各 1 条 FRAG1。
- Fragment trace validator 用 `size/tag/offset/src/dst` 和 MAC 长度关联；当前无 FRAGN，因此不宣称重组字节覆盖。
- ACK failure 与 Trace completeness 分离：所有 observed data TX 的 ACK arm 被拒，且无匹配 ACK completion；ACK 成功率在本轮模拟样本为 0。
- 工具单测：`python3 -m unittest discover -s tests/platforms/zephyr/c1b_diagnostics/tools -p 'test_*.py' -v` → 24/24 PASS；`python3 -m py_compile .../*.py` 与 `git diff --check` PASS。

首轮最终日志分析发现未分片帧和带 `outlen` 的 FRAG 日志两处 parser 兼容问题，修复后加回归并重新分析最终日志；此处报告的是修复后的 analyzer 结果。
