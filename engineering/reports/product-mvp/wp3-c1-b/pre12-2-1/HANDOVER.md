# PRE12.2.1 恢复检查点

UIM 调查基线 `f5834d6881010e010fadf9280c344a8f8da0a7ad`，分支 investigation/pre12-2-1-renode-ack-window。原始 PRE12.2 工作树保留。隔离候选位于 .worktrees/pre12-2-1-ppi-timing，HEAD `e2c5427dc24271ec3e3538dbb90652d8ce0f2848`。原始 Host `02d3260b11c3ee686d1cf71d1e1879f9ca38e9d3`，TEMP `902f64c335b78f3b6369d99ea79cf08047ce1009`，HAL `8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa`。

先读 ROOT_CAUSE_REPORT、EXPERIMENT_RESULTS、REVIEW 和 EVIDENCE_INDEX。优先隔离验证时钟与总线锁顺序、同周期事件优先级，再定位候选剩余失败。保留原始对照，使用相同 ELF 和配置重新开展可重复的反转试验。正式集成需完成硬件语义核查、连续成功、完整回归及独立复审。

PRE10 未启动。无推送、PR 或合并。真实硬件仍需独立设备验证。
