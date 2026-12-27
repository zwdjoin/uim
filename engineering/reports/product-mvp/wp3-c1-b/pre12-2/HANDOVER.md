# PRE12.2 恢复交接

当前 HAL 源码测试 PASS，TEMP 专项 PASS，联合仿真 PARTIAL，真实硬件 BLOCKED_EXTERNAL_DEPENDENCY，UIM 产品通信验收 PARTIAL。PRE10 未启动。两个修复包各自保留本地分支，未推送或合并。

## 工作区

- UIM 验证工作树为项目内 .worktrees/pre12-2-validation。
- HAL 为 .worktrees/pre12-2-nordic-hal，HEAD 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa。
- Infrastructure 为 .worktrees/pre12-2-renode-temp，HEAD 902f64c335b78f3b6369d99ea79cf08047ce1009。
- Host 为 .worktrees/pre12-2-renode-host，HEAD 02d3260b11c3ee686d1cf71d1e1879f9ca38e9d3。

先核对各工作树 HEAD、状态和本目录 SHA256SUMS。HAL 运行 `CC="clang -fsanitize=address,undefined -fno-omit-frame-pointer" python3 tests/uim_rx_init_lifecycle/run.py`。TEMP 使用 Infrastructure 的 PeripheralsTests 项目执行 NRF52840_TempTests，Host 平台须使用对应映射和子模块版本。

## 复现验证

现有本地工具链位于 /Users/zwd/work/codex/platform/dev-tools/uim-recovery-20261226。设置 UIM_ROOT 为 UIM 验证工作树，UIM_TOOLS_ROOT 为该工具链，HAL_ROOT 为指定 HAL 工作树，OUTPUT_ROOT 为新的项目内 build 子目录后运行 `bash tools/build-firmware.sh`。使用独立构建目录，避免覆盖已有产物。

在隔离 Renode 运行目录放置对应 Infrastructure DLL 和 Host 平台映射。使用已有 host 二进制及配套库，不覆盖正式安装。设置 DOTNET_ROOT、DOTNET_CLI_HOME、NUGET_PACKAGES 和 PATH 指向现有工具链。运行 `python3 tools/run-wireless.py --help` 查看所需 ELF、Robot、配置和输出参数。源码与配置 SHA 见证据索引。

下一步最小工作为单独批准 TIMER/PPI/EGU/RADIO 模型语义核验，优先验证 RX END 后计数基准、PPI 触发和 ACK ramp-up 窗口。将 S34 拆分成独立规范测试，消除其时钟锁、重入及接收窗口风险。完成后再验证原 HAL 的 ACK、三尺寸十次独立成功及连续运行。远端 CI 需后续推送授权。硬件准备见 HARDWARE-TEST.md。
