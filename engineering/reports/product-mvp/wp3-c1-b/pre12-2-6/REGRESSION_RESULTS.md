# 构建与回归

| 项目 | 本轮结果 | 证据包内文件 |
|---|---|---|
| Host CTest | 73/73 PASS | host-ctest.log |
| Python | 60/60 PASS，py_compile PASS | python-final-summary.log |
| nRF52840 产品参考配置 Clean Build | PASS | final-core-boot.build.log |
| Renode IPv6 Core/UDP | PASS | final-core_udp-control.run.log、final-core_udp-control.uart.log |
| Renode Ancillary | 20/20 PASS | final-ancillary.run.log、final-ancillary.uart.log、final-ancillary-verify.log |
| Renode RADIO | 18/18 PASS，0 skipped | regression-radio.log、regression-radio/radio.trx |
| Zephyr L2 组合、能力、竞争记忆、airtime、pacing | 8/8、9/9、10/10、11/11、12/12 PASS | ztest 对应 UART 和 Robot XML |
| Zephyr 最终事件恢复 | 标准及 MIN_BE=0 各 13/13 PASS | ztest-event-standard.uart.log、ztest-event-minzero.uart.log |
| Zephyr nRF5 基础及请求恢复 | 3/3、4/4 PASS | ztest-nrf5、ztest-request-recovery 对应 UART |
| TEMP/workqueue、RADIO 队列 | 沿用历史 1/1、2/2 | PRE12.2.1、PRE12.2.5 历史报告 |

各专项对应不同阶段 Zephyr 实验提交。配置和 ELF 版本见 evidence.zip 内 build-artifacts.json。产品参考构建未启用实验选项。初次 Core/UDP 自动化使用了错误的 Ztest 成功标记，导致运行器超时，保留 final-core_udp.run.log。随后使用项目 Core/UDP control.robot 获得通过结果。

初次多节点补充对照构建遗漏 EXTRA_CONF_FILE，实际使用默认配置。对应 multi-results-event-direct-7-verified 和 multi-results-event-direct-6-counts 的结果不可用于候选比较。修正后的构建以 fixed 命名，运行器新增配置校验和单元测试。诊断探针对时序有影响，带探针结果不能直接替代无探针结果。

仿真回归不代表真实双板 RF 或功耗验收通过。

## 后续验证

Python 60/60 PASS，py_compile PASS。Zephyr 重组缓存容量专项在 1 和 4 两个配置下各 1/1 PASS，证明两个未完成数据报竞争缓存时的行为。首次构建 libc 配置失败和首次运行缺 UARTLOG 的记录保留，修正后重新构建并通过。带锁的重组轨迹、逐帧 CSMA 和 RX 分配失败探针仅用于测试。
