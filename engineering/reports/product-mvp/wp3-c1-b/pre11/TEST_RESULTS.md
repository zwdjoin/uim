# Test Results

基线提交 `7d4e060928fa569fd92861b2fa59b488dd442e76`。当前变更仅位于 `tests/platforms/zephyr/c1b_diagnostics/` 与报告文件。

| 验证 | 结果 | 证据 |
|---|---|---|
| Trace/normalizer/schema Python 单元测试 | 30/30 PASS | 测试命令见 TRACE_VALIDATION.md |
| Host CTest | 73/73 PASS | evidence/pre11-host-ctest.log |
| nRF52840 clean build | PASS | evidence/pre11-nrf-clean.log |
| PRE6 Ancillary | 20/20 PASS | evidence/pre11-ancillary-final.uart.log |
| Renode IPv6 Core/UDP | 1/1 PASS | evidence/pre11-ipv6-robot.log |
| Renode RADIO | 18/18 PASS | evidence/pre11-radio-test.log |
| Renode 双节点 Core Frame 56 B，trace ON | 最终固件 3 次；Core/UDP 双向交付，ACK 未成功 | evidence/pre11-56-{repeat1,repeat2,final3}.* |
| Renode 双节点 512 B，trace ON | 最终固件 3 次；未完成交付，仅 FRAG1 | evidence/pre11-512-{repeat1,repeat2,final3}.* |
| Renode 双节点 1080 B，trace ON | 最终固件 3 次；未完成交付，仅 FRAG1 | evidence/pre11-1080-{repeat1,repeat2,final3}.* |
| 56 B trace OFF | 两节点 done=1 | evidence/*off-final3.uart.log |
| PR #139 GitHub CI | 必需检查全部 PASS；macOS bootstrap SKIPPED | [PR #139](https://github.com/zwdjoin/uim/pull/139)，head `898cd7788e91931861ce2332dedee0cba8a525fb` |
| 真实双节点 RF | BLOCKED，无硬件 | 本轮设备检查无可用 nRF52840 串口 |

Renode IPv6 regression 使用现存 `zephyr-measurement` test-only pool counter copy；无线/ancillary build 使用现存 Zephyr v3.7.0 环境。未下载依赖。精确产物 SHA 见 EVIDENCE_INDEX。
