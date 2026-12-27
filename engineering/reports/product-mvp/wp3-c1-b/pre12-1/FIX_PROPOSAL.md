# 最小修复建议（未实施）

本轮只提出方案，不授权产品修复。

## A. 首选：修复/替换 Renode TIMER 模型语义

层级：Renode `NRF52840_Timer` 与 PPI/TIMER 集成。按 nRF52840 规范实现 SHUTDOWN、SHORTS 与单一共享计数器的 compare/shortcut 语义，并编写 peripheral 定向测试，覆盖 START/STOP/CLEAR/COMPARE/SHORTS/SHUTDOWN 与 PPI 触发顺序。预计修改 Renode Infrastructure model/test，不修改 UIM、Zephyr、Nordic HAL 或 RADIO 行为。RAM/Flash/Stack 对固件无影响；模拟执行时延会改变模型行为，须用原始基线和完整 regression 分开报告。协议兼容风险低，模型兼容风险需评估。

## B. 保守替代方案

在 UIM 仓库提供可重复的 Renode compatibility note / environment gate：明确此 Renode Timer 模型无法代表 HAL ACK path，禁止把该平台用于 ACK 验收；同时将真实硬件两节点测试作为 ACK/FRAGN 结论前置项。此项不声称修复，也不修改通信行为。

## C. 如实板复现后才考虑的生产候选

若两节点实板独立复现相同 TIMER 生命周期错误，另开授权任务，由维护者决定是否修 Nordic HAL；先列出具体函数/状态与芯片规范证据，再做最小补丁、静态 footprint/时延和 ACK/CSMA/分片回归。本轮不能把 Renode-specific 结果直接搬到 HAL。

## 不建议

关闭 ACK、切换 ALOHA、扩大 Retry、改变 CSMA-CA、修改 6LoWPAN 失败语义或直接修 RADIO 模型行为。这些会掩盖/改变被调查路径，且不由当前授权覆盖。

任何产品通信/HAL 修复需要新的明确实施授权。Renode Infrastructure 开源模型修复如要提交，也需要独立范围和 review；本轮未提交。
