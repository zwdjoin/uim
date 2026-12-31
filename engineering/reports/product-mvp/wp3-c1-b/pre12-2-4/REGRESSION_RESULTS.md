## 最新持续验证与交付状态

Host CTest 73/73，Python 诊断工具 36/36，py_compile 通过。nRF52840 core_boot clean build 和候选无线测试固件 clean build 通过。Zephyr 实际 L2 ztest 在重试配置 0、2、7 下通过，包含 ACK 重试及接收去重。Renode TEMP/工作队列专项 1/1、RADIO 队列专项 2/2 通过。

隔离历史模型源码测试 48/48 通过，源码与固定无线运行时二进制的对应关系未完全确认。无线运行使用固定二进制，未修改模型。没有真实双板 RF 验收。原始输出见 regression-logs.zip。最终提交的 GitHub CI 结论以 PR 描述中绑定的精确 Head 记录，SKIPPED 单独列出。

---

## 历史记录

# 回归状态

各候选实验版 nRF52840 固件构建成功，具体配置及 ELF 哈希见 evidence 的 results.json。实验编译不等同于正式 clean build 验收。

本轮尚无通过前置测试的候选，未完成 30 次稳定性、完整 L2、ACK 丢失恢复、连续通信、Renode 外设全回归和正式 clean build 验收。历史 PRE12.2.3 结果仅为基线，不能计为本轮候选通过。CI 需以实际 PR Head 的运行结果为准。

本轮诊断工具运行 30/30 单测通过，py_compile 通过。报告 SHA256SUMS 已在本地校验，独立 Reviewer 对 Git 对象校验通过。技术 Review 仍为 FAIL。
