# 基线

UIM 起点 56bbb6bc7c7391e0f6de672ab4b9640896eccecc，GitHub main f18458174fe6a67eb1971c1abcc0fe604eb14b92。工作树独立，PR #141 保持 Draft / OPEN。

Zephyr 依次从 7665c3ca0f634696a723883eab7368a2f2ff61e6 应用上一轮 zephyr-experiment.patch 到 7f3a27e16fceada348cd634dab9dd836f85c0be2，再应用本目录 patches 中的 combined-cca、contention-memory、sticky-and-capability、airtime-experiment 补丁。最后提交 58fc8356076c606f49e2c6a9d0b11fd5bb63ebf6。

每个构建另应用项目已有 PRE6 Socket 补丁，SHA256 为 130166730d93dfd2da69e27b41197a98e1116f900f27e3f65a18d4fbd9ab6237。该补丁只在隔离 Zephyr 工作树应用，未修改补丁内容。

Nordic HAL 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa，Renode Host cfd6808b2a242d72e7adde457aaf6332ce9190ef，Infrastructure cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9，SDK 0.17.4，macOS 26.6.2 arm64。Renode Infrastructure 二进制 SHA256 见证据包。

早期对照和长测使用较早的实验提交。各 ELF 版本字符串、配置及哈希记录于证据包。文件只保存在本地构建目录，Git 不包含 ELF。UIM 测试源码在构建时含未提交改动。
