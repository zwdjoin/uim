## 最新持续验证与交付状态

evidence/pre12-2-4-current/ 包含 suite-summary.json、各系列 results.json、原始 UART 压缩包、original-file-manifest.json、trace-summary.json、trace-totals.json、passive-air-summary.json、failure-timelines.json、观测事件计数及回归输出。results.json 记录实际命令、种子、配置和固件哈希。压缩包中文件保持原始字节。

当前所有 results.json 引用的配置均按 SHA256 保存在 evidence/configs/，覆盖检查见 config-audit.json。

本地 ELF 未提交，local-build-artifacts.json 记录路径、大小及哈希，干净 checkout 无法校验这些本地产物。补丁与实验配置的重建信息见 FIX_REPORT.md。SHA256SUMS 仅覆盖仓库中本目录文件。可使用 tools 下的 pre12_2_4_trace_stats.py 和 pre12_2_4_air_analyze.py 离线复核。

---

## 历史记录

# 证据索引

- `evidence/<系列>/results.json` 保留原始运行结果、命令、种子、ELF 与配置 SHA256、运行时 SHA256。
- `evidence/<系列>/seed-<种子>-<载荷字节>/{A,B}.uart.log` 为原始 UART 输出。未重新生成。
- `evidence/configs/<SHA256>.config` 为按哈希去重的 Zephyr 配置。配置不包含所有 CMake 应用参数，角色和载荷以命令路径、实验记录及源码为准。
- `evidence/local-artifact-audit.json` 列出本地 ELF 已改变的记录。cca-tx、cca-defer 和 ifs-observe 的部分 ELF 在重建时被覆盖，原运行记录保留原哈希，当前文件不能验证旧 ELF。固件未提交到 Git。
- `patches/*-full-experiment.patch` 是相对 Zephyr 7665c3ca 的实验差异，包含各自诊断及实验变更。精确 HEAD 见 TEST_RESULTS.md。旧单项补丁保留用于查阅。
- `SHA256SUMS` 校验本目录中已提交文件。运行 `shasum -a 256 -c SHA256SUMS`，不会校验未提交 ELF。
- PRE12.1、PRE12.2、PRE12.2.1、PRE12.2.2、PRE12.2.3 历史报告分别位于同级 pre12-1、pre12-2、pre12-2-1、pre12-2-2、pre12-2-3。历史原始资料与补丁保持原位置。
- 本轮 UIM 基线 b11081490823f9d83cecdca42d64eb4a183a06c8，Nordic HAL 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa。
- Renode Host cfd6808b2a242d72e7adde457aaf6332ce9190ef，Infrastructure cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9。模型未修改。
- 测试脚本为 tests/platforms/zephyr/c1b_diagnostics/tools/pre12_2_4_series.py，日志汇总工具为同目录 pre12_2_4_summarize.py。仅用于观察，不能替代原始数据。

## 复现范围

以 Zephyr 基线应用对应 full-experiment.patch，使用锁定的 Nordic HAL、SDK 0.17.4 和现有本地模块。构建 nrf52840dk/nrf52840，UIM_ROOT 指向本工作树，C1B_ROLE 分别为 A、B，C1B_SIMULTANEOUS=ON，C1B_TRACE=OFF。C1B_MAC_OBSERVE=ON 启用测试观测。载荷分别为 456、1024，对应 512 B、1080 B Core 帧。按系列启用对应 Kconfig，完整配置见 configs。

通过脚本传入现有 Renode runtime、config、构建目录和种子。原始命令保存在每次运行记录中。路径为当时本机路径，其他机器须替换。部分旧 ELF 已不可用，不能声称干净 checkout 可验证其二进制哈希。

事件 14 在旧系列的 d 为 CCA 标志，新 linked-series 的 d 为尝试编号，与事件 15 对应。旧日志保持原样。
