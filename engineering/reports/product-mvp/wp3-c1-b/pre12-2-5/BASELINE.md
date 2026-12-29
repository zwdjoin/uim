# 基线与复现

| 项目 | 版本 |
|---|---|
| UIM 起点 | 1fced33f7223b64b3ae4c82c194f097db4d30883 |
| GitHub main 起点 | f18458174fe6a67eb1971c1abcc0fe604eb14b92 |
| Zephyr 实验起点 | 7665c3ca0f634696a723883eab7368a2f2ff61e6 |
| Zephyr 第一补丁结果 | 7f3a27e16fceada348cd634dab9dd836f85c0be2 |
| Zephyr 两补丁结果 | 9098351c66639859cf631b4f2edf3380d5755b15 |
| Nordic HAL | 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa |
| Renode Host 固定版本 | cfd6808b2a242d72e7adde457aaf6332ce9190ef |
| Renode Infrastructure 固定版本 | cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9 |
| Infrastructure.dll SHA256 | 96c2f5d8a658ae40fb70b567b2fed324c14794928c91013f271ec91219beba3e |
| Zephyr SDK | 0.17.4 |
| 主机 | macOS 26.6.2，arm64 |

Renode 源版本来自 PRE12.2.4 固定运行时记录，当前使用的二进制哈希见上表。未重建 Renode。历史工具链及项目资产保持原状。

前期对照使用相同 Zephyr 实验源码，不含项目已有 PRE6 Socket 补丁。该补丁只影响控制消息处理。后续在隔离的 Zephyr 工作树应用项目现有补丁，重复主要 1080 B 对照，并严格验证 Ancillary 与产品构建。补丁位于 `platforms/zephyr/patches/v3.7.0-socket-ancillary-truncation.patch`，SHA256 为 `130166730d93dfd2da69e27b41197a98e1116f900f27e3f65a18d4fbd9ab6237`。

实验构建使用本地 SDK、HAL、CMSIS、Mbed TLS 和已有依赖，禁止下载。测试源码在开发期间包含未提交改动。证据包记录每个本地 ELF 的大小和哈希、配置哈希及构建时 Zephyr 版本字符串。ELF 未提交到仓库，需本地重建后核对。

## 复现步骤

在项目内独立 Zephyr 工作树从上述起点依次应用 `patches/zephyr-experiment.patch` 和 `patches/zephyr-rx-completion-experiment.patch`。如需项目完整 Socket 基线，再应用项目已有 PRE6 补丁。应用前先检查工作树状态与补丁适用性。

设置 `UIM_ROOT`、`ZEPHYR_BASE`、`ZEPHYR_SDK_INSTALL_DIR`、`ZEPHYR_MODULES`、`PYTHON`、`MONOCYPHER`、`PSA_CRYPTO` 和 `BUILD_ROOT`。使用现有本地依赖目录。测试脚本在 `tests/platforms/zephyr/c1b_diagnostics/tools/` 下。

运行 `pre12_2_5_build.sh max 1024 simultaneous` 可构建 1080 B 双节点固件。其第二参数为应用载荷字节数，56/512/1080 B Core 对应 0/456/1024。用 `pre12_2_4_series.py` 指定运行时、配置、构建目录、输出目录、文件模板、种子和连续模式。矩阵脚本会分别记录正常和丢 ACK 的结果。多节点及阶段分析脚本的参数可通过各自的 `--help` 查看。
