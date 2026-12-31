# 复现说明

候选以 Zephyr `7665c3ca0f634696a723883eab7368a2f2ff61e6` 为基线。候选源码为 `93d5cd0c75a0a3ecd4013326f35eac95fae4239c`。两个诊断补丁分别从候选开始应用，不能同时应用。对应补丁为 `patches/zephyr-backoff-deadline.patch`。固定 Nordic HAL 为 `8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa`。

使用 Zephyr SDK 0.17.4、nRF52840 DK、已有离线依赖和固定 Renode 运行时。无线运行时 Infrastructure.dll SHA256 为 `96c2f5d8a658ae40fb70b567b2fed324c14794928c91013f271ec91219beba3e`。运行时配置、源码目录和实际命令见各系列 results.json。ELF 的本地路径、大小及哈希见 local-build-artifacts.json。构建产物未提交。

设置 `ZEPHYR_BASE`、`ZEPHYR_SDK_INSTALL_DIR`、`ZEPHYR_TOOLCHAIN_VARIANT=zephyr`，并令 `UIM` 指向本工作树、`MODULES` 指向分号分隔的固定 HAL/CMSIS/Mbed TLS 路径。使用本地已验证依赖目录替换下列变量。

```sh
cmake -S "$UIM/tests/platforms/zephyr/c1b_diagnostics/wireless" -B "$BUILD" -G Ninja \
  -DBOARD=nrf52840dk/nrf52840 -DUIM_ROOT="$UIM" -DZEPHYR_MODULES="$MODULES" \
  -DEXTRA_CONF_FILE="$UIM/tests/platforms/zephyr/c1b_diagnostics/wireless/max_backoff.conf" \
  -DC1B_ROLE=A -DC1B_PAYLOAD_SIZE=1024 -DC1B_SIMULTANEOUS=ON \
  -DC1B_READY_BARRIER=ON -DC1B_CONCURRENT_CONTINUOUS=ON -DC1B_TRACE=OFF \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DFETCHCONTENT_SOURCE_DIR_UIM_MONOCYPHER="$MONOCYPHER" \
  -DFETCHCONTENT_SOURCE_DIR_UIM_TF_PSA_CRYPTO="$PSA"
cmake --build "$BUILD" --clean-first
```

以 B 角色及相应包长重复构建。运行 `tests/platforms/zephyr/c1b_diagnostics/tools/pre12_2_4_series.py`，指定现有 Renode runtime、config、build、output 和 seed。连续模式加 `--barrier --continuous`，受控丢 ACK 加 `--drop-ack`。构建目录命名可用 `--template` 指定。脚本保留实际命令、配置及 ELF 哈希。每次运行输出目录须为新目录。
