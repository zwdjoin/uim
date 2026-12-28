# 回归状态

各候选实验版 nRF52840 固件构建成功，具体配置及 ELF 哈希见 evidence 的 results.json。实验编译不等同于正式 clean build 验收。

本轮尚无通过前置测试的候选，未完成 30 次稳定性、完整 L2、ACK 丢失恢复、连续通信、Renode 外设全回归和正式 clean build 验收。历史 PRE12.2.3 结果仅为基线，不能计为本轮候选通过。CI 需以实际 PR Head 的运行结果为准。

本轮诊断工具运行 30/30 单测通过，py_compile 通过。报告 SHA256SUMS 已在本地校验，独立 Reviewer 对 Git 对象校验通过。技术 Review 仍为 FAIL。
