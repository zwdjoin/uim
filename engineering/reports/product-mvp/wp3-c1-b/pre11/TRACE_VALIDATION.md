# Trace Validation

最终固件在 56/512/1080 B 各运行 3 次；九组 `verify_capture.py` 均为 `observed_trace_complete=true`，即 9/9 ring boundaries、sequence、dropped counters、节点 RADIO metadata 和可见 fragment/MAC 关联完整。这个指标只表示观测记录完整；并不要求 ACK 成功，也不意味着无线流程成功。

- Ring capacities：Core 64、fragment 64、RADIO 128。九组最终固件运行的全节点 peak 最大值分别为 Core 5/64、fragment 1/64、RADIO 62/128；所有 ring dropped=0。
- 最终各节点峰值/记录数：RADIO 56 B A/B 62/59，512 B 57/53，1080 B 59/50；所有 dropped=0。Core 56 B 两节点 peak=5；512/1080 发送端 peak=2、未触发 Core receive/deliver。Fragment ring 最多 1 条，接收端各 1 条 FRAG1。
- Fragment trace validator 用 `size/tag/offset/src/dst` 和 MAC 长度关联；当前无 FRAGN，因此不宣称重组字节覆盖。
- schema 校验逐次结果：所有 9 次 `trace_integrity_status=PASS`、`ack_status=FAIL`、`ack_success_rate=0.0`。56 B 每次 `fragment_status/reassembly_status=UNKNOWN`、Core/UDP delivery=PASS；512/1080 B 每次 fragment/reassembly/Core/UDP 均 INCOMPLETE，fragment receive completeness 和 reassembly success rate 为 0.0。ACK 失败与 Trace completeness 分离。
- 工具单测：`python3 -m unittest discover -s tests/platforms/zephyr/c1b_diagnostics/tools -p 'test_*.py' -v` → 29/29 PASS；`python3 -m py_compile .../*.py` 与 `git diff --check` PASS。

首轮最终日志分析发现未分片帧和带 `outlen` 的 FRAG 日志两处 parser 兼容问题，修复后加回归并重新分析最终日志；此处报告的是修复后的 analyzer 结果。
