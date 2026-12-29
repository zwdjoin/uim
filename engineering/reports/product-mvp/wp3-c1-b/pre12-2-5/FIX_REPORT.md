# 实验修复

补丁按顺序应用于 Zephyr `7665c3ca0f634696a723883eab7368a2f2ff61e6`。

1. `patches/zephyr-experiment.patch` 复用可选截止时间睡眠，实验性区分 nRF5 CCA 请求失败与信道忙，为未执行的 CCA 设置独立有界恢复。增加 L2 与驱动测试。
2. `patches/zephyr-rx-completion-experiment.patch` 增加单独开关，尝试在接收完成通知后重新申请 CCA，包含超时和受控回调测试。

所有新增 Kconfig 默认关闭。修改限于独立 Zephyr 实验工作树，未修改 Nordic HAL 和 Renode RADIO 模型。补丁没有合入上游 Zephyr。UIM 变更限于测试固件、实验配置、测量工具与报告。

风险包括一般 EIO 可能代表永久错误、回调与请求的关联需要在真实设备验证、接收通知可能来自其他帧，以及额外等待带来的时延。实验代码不应直接作为生产默认。
