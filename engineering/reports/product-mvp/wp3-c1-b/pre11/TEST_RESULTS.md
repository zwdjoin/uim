# Test Results

产品基线为 `7d4e060928fa569fd92861b2fa59b488dd442e76`。本轮交付修订只变更证据清单/报告及重复日志归档，不改测试工具或产品代码。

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
| PR #139 历史 CI | 在交付修订前 head `b7aebef04c875b01834b439d6bb88ee0fe8b5ddd` 上，push 事件 10 个 job PASS、1 个 macOS bootstrap SKIPPED；PR 事件也是 10 PASS、1 SKIPPED。合计 20 PASS、2 SKIPPED；不代表修订后 head 已通过 | Push runs `51975383160`, `51975383163`, `51975383167`, `51975383168`; PR runs `51975389680`, `51975389580`, `51975389604`, `51975389598`; 当前 head 见 [PR checks](https://github.com/zwdjoin/uim/pull/139/checks) |
| PR #139 最终交付 Head `19d359956672d0456650df4136f36728208506dd` CI | 10 SUCCESS、1 SKIPPED、0 FAIL、0 PENDING；macOS Bootstrap 按 workflow 配置 SKIPPED，不计通过 | Studio run `51978314255`；Studio UI `51978314283`；Bootstrap structural checks `51978314254`；WP3-B Zephyr Core-only `51978314290`；逐 job 结果见 EVIDENCE_INDEX.md |
| 真实双节点 RF | BLOCKED，无硬件 | 本轮设备检查无可用 nRF52840 串口 |

Renode IPv6 regression 使用现存 `zephyr-measurement` test-only pool counter copy；无线/ancillary build 使用现存 Zephyr v3.7.0 环境。未下载依赖。本轮交付修订后的 PR checks 必须绑定当前最终 head 单独核验。仓库文件校验与本地 ELF 校验分列于 `SHA256SUMS`、`BUILD_ARTIFACTS.sha256`；精确配置/尺寸/哈希/适用范围见 EVIDENCE_INDEX。


Delivery recheck note: this revision changes only evidence manifests, duplicate-name archival, and report provenance. Firmware and diagnostic tool sources are unchanged. Existing Host/nRF/Renode results remain valid for the unchanged sources; Python unittest and py_compile are rerun for this revision.
