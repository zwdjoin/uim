# 证据索引

证据包保存各系列的原始 UART、运行结果、测试输出和配置哈希。包内 `SHA256SUMS` 校验解包文件。固件保留在本地构建目录，证据清单记录文件大小、配置和哈希，干净克隆不能验证未提交 ELF。

历史证据保留在同级 `pre12-2-4/` 及其索引中。本轮实验未覆盖历史日志。源代码补丁在 `patches/`，应用顺序见 FIX_REPORT.md。运行汇总见 MEASUREMENTS.json。

重现使用测试目录的 `pre12_2_5_build.sh`、`pre12_2_5_matrix.py`、`pre12_2_5_multinode.py` 与 `pre12_2_4_series.py`。需要已安装的本地 Zephyr SDK 0.17.4、固定 HAL、离线依赖和固定 Renode。所有实验固件均为 nRF52840 DK 目标。构建工具要求环境变量，见脚本开头。

证据包同时保留未应用 PRE6 补丁时的 Ancillary 失败和应用补丁后的严格复测，以及两种源码状态的独立矩阵。包内 build-artifacts.json 标明本地 ELF 大小、哈希与配置哈希。
