# PRE12.1 实验结果

## 复现及 Trace 开关对照

基础 3 次 Trace OFF 与 3 次 Trace ON 均复现 ACK arm false。恢复原 Renode source/Infrastructure binary 后的精确基线 OFF/ON 也都失败。各 run 保留 A/B UART、runner log、Robot XML。应用 done=1 是 Core/UDP 层现象，不代表 MAC ACK 成功。

最终 OFF/ON 构建共用 Zephyr `.config` SHA256 `fdd6552ecf56b86638f150cef631b77a7b85627cb9f9d665113d989a67b73568`。ELF：A OFF `53b791a85d4de744651a0d235b25fef7feda2641f908ea8f847b84b83907692b`；A ON `9d8ab6d6185a09829fb93eeb4e6c549dc3f45587741880bcd48a381d67a87f61`；B OFF `faf004015783fe458405579bba3f4dbb8eb31dae7aacda622e383b1e3e3f6705`；B ON `e5ce3a68162fbd176eebc49565a25347503c692acb34a72e73a6603116bf9c9b`。OFF Flash 230,056/230,072 B，RAM 82,120 B；ON Flash 234,276/234,292 B，RAM 112,136 B。差异约 4.2 KB Flash、30,016 B RAM。见 `BUILD_ARTIFACTS.sha256` 和 `evidence/build-artifacts/`。

## 判别实验

| 实验 | 实际变动 | 结果 | 判定 |
|---|---|---|---|
| timer-model-no-start | Timer stand-in 含 SHORTS，未加 HAL START override | counter=1、RADIO disabled、arm false | Timer stand-in 单独不充分 |
| STOP+CLEAR only | copied HAL 清理生命周期 | timer count 降至约 5K，但 arm 仍 false | 单独计数器清零/停止不充分 |
| baseline Timer + copied HAL START/延迟 | baseline Timer，HAL START 与固定 delay 均启用 | A/B `ACK_ARM_RETURN=false` | 新增基线因子对照，未恢复 |
| Timer stand-in + copied HAL START/延迟 | 临时 Timer stand-in 与 copied HAL，RADIO 模型不改 | 两轮独立 A/B 都有 arm true、ACK TX start/completion、对端 ACK RX complete | 仅该组合在两轮中正向；其他七个组合均 false，见完整矩阵 |

原始 baseline 的精确末轮日志见 `evidence/baseline-final-exact-traceoff/` 与 `...traceon/`。辅助阶段证据以子目录名标识，不应与基线混为一组。所有原始 run 文件在仓库，不重新生成替代。

## 新增因素对照

采用 Zephyr 6.1 Robot 与同一 `.config`/Renode RADIO model，做完了 Timer peripheral × copied HAL START × copied HAL delay 的 2×2×2 对照。四个 baseline Timer 条件均 `ACK_ARM_RETURN result=0`；Timer stand-in 下 no-start、delay-only、START-only 也 false，START+delay 两次 ACK lifecycle 完成。有效 Robot run PASS（表示测试执行完整，不是 ACK PASS）。ELF/UART/Robot XML/map/config/CMakeCache/patch 均保存在对应 `evidence/factor-baseline-timer-*` 目录，SHA 在 BUILD_ARTIFACTS.sha256/SHA256SUMS。

| Timer 模型条件 | HAL 因素 | 结果 |
|---|---|---|
| baseline | 无额外 START、无 delay | false（精确基线） |
| baseline | 无 START、有 128-cycle delay | false |
| baseline | START、无 delay | false |
| baseline | START + 128-cycle delay | false |
| Timer stand-in | 无额外 START | false |
| Timer stand-in | delay、无 START | false（timer-model-delay-only） |
| Timer stand-in | START、无 delay | false（branch=4，RADIO disabled） |
| Timer stand-in | START + delay | 两次 A/B ACK arm/TX/RX 完成 |

这支持 Timer 模型与 HAL 调度干预之间存在交互：在 copied HAL START+delay 条件固定时，baseline Timer 失败而 stand-in 成功。它不证明 stand-in 单独足够，也不证明生产 HAL 在真实硬件上需额外 START。Timer stand-in 是临时试验模型，不是完整/正式 Renode 修复；产品/硬件根因不据此确认。

## 因果结论限制

目前可确认的故障近因是 HAL 检查时 RADIO DISABLED、TXREADY=0 且 TIMER 调度条件失败。Renode Timer 模型缺 SHORTS/SHUTDOWN 和共享 CC 语义有源码证据。完整矩阵显示，在 baseline Timer 上 delay-only、START-only、START+delay 均失败；在 Timer stand-in 上，START-only 和 delay-only 失败，二者组合两轮通过。这证实本仿真试验中存在多因素交互，尚不能把根因压缩为 Timer 单一缺陷或直接外推真实硬件。剩余内部边界是 stand-in 是否准确表示完整 nRF52840 Timer/PPI 生命周期；生产 HAL 在真实硬件上是否命中同一状态仍需两节点 RF 设备。

## 验收边界

本轮完成 Renode 软件诊断判别实验；没有执行正式无线验收，没有真实硬件，没有 PRE10。没有对本轮新增 diagnostic probe 之外的产品固件提交验证；不声称 Host CTest、nRF Clean Build 或真实无线验收在本轮重新通过。历史 PRE11/PRE12 测试结果仅按原报告保留。
