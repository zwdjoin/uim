# 基线与复现

UIM 起点 56bbb6bc7c7391e0f6de672ab4b9640896eccecc，main 核对值 f18458174fe6a67eb1971c1abcc0fe604eb14b92。沿用 PR #141 的独立工作树。macOS 26.6.2，arm64，Zephyr SDK 0.17.4。

Zephyr 从 7665c3ca0f634696a723883eab7368a2f2ff61e6 开始，先应用 PRE12.2.5 的 zephyr-experiment.patch，得到实验树 7f3a27e16fceada348cd634dab9dd836f85c0be2。依次应用本目录的 combined-cca、contention-memory、sticky-and-capability、airtime-experiment 、pacing-experiment、receive-recovery-experiment、receive-trace 和 request-recovery-tests。pacing 实验树为 b7368e9254458552ea75f5c1d434e8176dc5906e，接收恢复实验树为 c8e52fc5f0e773fd7101b0987dd27b3516de42b4，加入请求轨迹及驱动测试后的请求轨迹和驱动测试树为 90ca54ada33edb7a4472d79837d440c93a592037。经过 event-branch-normalization 和 event-retry-experiment 后最终实验树为 0ee5518b3fb944d250c513f3bf4851f807583d57。不同测试使用这些阶段的不同提交，不能将所有结果归于最后一版。

构建另应用仓库已有的 platforms/zephyr/patches/v3.7.0-socket-ancillary-truncation.patch，补丁 SHA256 为 130166730d93dfd2da69e27b41197a98e1116f900f27e3f65a18d4fbd9ab6237。修改后的 sockets.c SHA256 为 e8abbb95712e0ffa3340c43ec3bfcc8f75c8573b37d6d0503a98ee1682e013d4。没有更改其内容。

Nordic HAL 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa，Renode Host cfd6808b2a242d72e7adde457aaf6332ce9190ef，Infrastructure cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9。Infrastructure.dll SHA256 为 96c2f5d8a658ae40fb70b567b2fed324c14794928c91013f271ec91219beba3e。未重建或修改 HAL 和 Renode 模型。

复现时在项目内准备独立、干净的指定 Zephyr 工作树，运行 tests/platforms/zephyr/c1b_diagnostics/tools/pre12_2_6_apply.sh 并传入其绝对路径。脚本拒绝非基线或有改动的工作树，按顺序检查并应用补丁，保留未提交变更。已在独立工作树验证，26 个变更文件（包含已有 PRE6 Socket 补丁）与实验树逐字节一致。构建所需变量与 PRE12.2.5 的 BASELINE.md 一致。配置和本地 ELF 哈希见 evidence.zip 的 build-artifacts.json。ELF 没有提交到 Git，需按配置重建。

构建脚本和测试命令见本目录 HANDOVER.md。56、512、1080 B Core 对应 0、456、1024 B 应用载荷。

前序 pacing 补丁用于复现单独的 pacing 实验。归一化补丁将分叉的 L2 文件恢复至请求轨迹分支，再应用事件重试实验。最终重建逐字节比对 26 个文件通过，包含既有 PRE6 Socket 补丁。

## 后续独立实验

事件加空口时间控制的 Zephyr 提交为 8c68d4068038d4f73c0b01d714049fcf40dea866。分离退避扩张的 no-boost 版本为 1039cc6a0e238d2cdc770395a4aaf178e0bb59b0。最终失败后调整初始竞争优先级的版本为 cd83b8802944948f8f28234f73489438e32d4956。各固件版本见包内 build-artifacts.json，部分构建早于仅增加测试的最后提交。

在干净的 7665c3ca 工作树运行 pre12_2_6_apply.sh 时，可选 --event-pacing、--paced-no-boost 或 --access-priority。三条路径互斥。无选项时重放事件恢复基线。各路径均已使用独立工作树实际应用并逐字节核对 26 个文件，比较结果保存在包内 reproduction 日志。附加选项不能互相叠加。

## 测试资源配置

多节点与双节点候选的 profile 名称包含 cache4-pkt48，实际 .config 应核对重组缓存 4 和 RX 描述符 48。多节点基础配置 RX 数据缓冲为 48，双节点 wireless 基础配置为 32。两者不可直接比较 RAM 或吞吐。单独的 pool48 实验同时增数据缓冲至 96，不作为最小候选。

多节点运行器以 profile 名称选择 RX 线程和窗口，现核对 CMakeCache 中的实际开关。独立比较 3/5、6/8、7/8、8/8 时同时核对实际 MIN_BE 与 MAX_BE。带探针和无探针使用不同构建目录。
