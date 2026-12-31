## 最新持续验证与交付状态

候选 Zephyr 基线 7665c3ca0f634696a723883eab7368a2f2ff61e6，候选 93d5cd0c75a0a3ecd4013326f35eac95fae4239c。补丁 patches/zephyr-backoff-deadline.patch 增加默认关闭的睡眠退避选项及截止时间等待。实验配置 max_backoff.conf 使用 8/8；max_window_only.conf 用于不启用睡眠的对照。应用补丁和实验配置需要单独集成，当前 UIM 产品默认配置未启用。

patches/zephyr-causal-observation.patch 和 patches/zephyr-failure-observation.patch 为测试观测补丁，禁止作为产品修复使用。后者在清理未使用的诊断变量后重新生成，原始失败证据由清理前等价观测代码产生。UIM 变更限于测试、工具、配置和报告。

---

## 历史记录

# 修复结果

没有通过完整验收的正式修复。UIM 变更仅包含测试观测、实验配置和脚本。Zephyr 候选保存为 patches 中的独立补丁，默认关闭实验开关，不应用到产品基线。

cca-defer 是目前部分样本改善的候选，仍有 EBUSY 和 ACK 超时，且调度拒绝分类与额外等待未经充分论证。独立 Review 未通过。需补足因果证据并重新设计最小修复，逐项验证后才可继续验收。
