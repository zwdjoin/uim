# Nordic HAL 修复

原始版本在同步前置条件审批期间执行 RX 初始化，随后外层请求再次执行，可能重新启用 PPI ch7。ch7 属于 TRX ramp-up 配置，连接 RXEN 并与 PPI 组关闭路径配对。它在先前触发已消费后被再次配置，可能在后续 DISABLED 事件上重触发。历史证据见 PRE12.1 的 CAUSAL-RESULTS.md 和本轮保留的 S34 诊断补丁。

修复在 nrf_802154_core.c 中对同一次软件 RX 请求记录完成代次、状态代次、接收窗口和执行优先级。只有同步审批已成功完成且请求仍有效时才跳过外层重复初始化。拒绝、时隙结束、嵌套状态变化和不同中断优先级使认证失效。硬件触发和 abort/fallback 保留原路径。相同保护用于 idle 恢复与 ACK pending 恢复。没有无条件关闭 ch7。其他 PPI 通道由原有 TRX 路径管理。

驱动临界区与单核 Cortex-M 是本方案的前提。异步时钟通知可能抢占，因此额外验证执行优先级，并用代次避免过期完成写入。真实硬件抢占、时隙撤销和空口事件顺序仍需板级验证。

最终提交 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa。源码提取测试覆盖 11 个场景、1000 次重复及外层 scope 恢复。ASan/UBSan 通过，详见 evidence/logs/hal-lifecycle.log.gz。测试中的无线操作和调度回调为 stub。独立源码复核通过，正常模型下的完整 ACK 验收仍未通过。

文件包括 drivers/nrf_802154/driver/src/nrf_802154_core.c 和 tests/uim_rx_init_lifecycle 下的 README.md、extract.py、run.py、test.c。完整差异见 patches/nordic-hal.patch。
