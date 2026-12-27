# PRE12.1 实验结果

## 复现及 Trace 开关对照

基础 3 次 Trace OFF 与 3 次 Trace ON 均复现 ACK arm false。恢复原 Renode source/Infrastructure binary 后的精确基线 OFF/ON 也都失败。各 run 保留 A/B UART、runner log、Robot XML。应用 done=1 是 Core/UDP 层现象，不代表 MAC ACK 成功。

最终 OFF/ON 构建共用 Zephyr `.config` SHA256 `fdd6552ecf56b86638f150cef631b77a7b85627cb9f9d665113d989a67b73568`。ELF：A OFF `53b791a85d4de744651a0d235b25fef7feda2641f908ea8f847b84b83907692b`；A ON `9d8ab6d6185a09829fb93eeb4e6c549dc3f45587741880bcd48a381d67a87f61`；B OFF `faf004015783fe458405579bba3f4dbb8eb31dae7aacda622e383b1e3e3f6705`；B ON `e5ce3a68162fbd176eebc49565a25347503c692acb34a72e73a6603116bf9c9b`。OFF Flash 230,056/230,072 B，RAM 82,120 B；ON Flash 234,276/234,292 B，RAM 112,136 B。差异约 4.2 KB Flash、30,016 B RAM。见 `BUILD_ARTIFACTS.sha256` 和 `evidence/build-artifacts/`。

## 判别实验

| 实验 | 实际变动 | 结果 | 判定 |
|---|---|---|---|
| timer-model-no-start | 仅 copied HAL START 干预 / 试验态 | ACK arm 仍 false | 单独 START 不充分 |
| STOP+CLEAR only | copied HAL 清理生命周期 | timer count 降至约 5K，但 arm 仍 false | 单独计数器清零/停止不充分 |
| Timer model stand-in + copied HAL START/延迟 | 临时 Timer 语义 stand-in 与 copied HAL，RADIO 模型不改 | 两轮独立 A/B 都有 arm true、ACK TX start/completion、对端 ACK RX complete | 与 Timer/PPI 调度链关联的因果支持；不构成正式修复 |

原始 baseline 的精确末轮日志见 `evidence/baseline-final-exact-traceoff/` 与 `...traceon/`。辅助阶段证据以子目录名标识，不应与基线混为一组。所有原始 run 文件在仓库，不重新生成替代。

## 验收边界

本轮完成 Renode 软件诊断判别实验；没有执行正式无线验收，没有真实硬件，没有 PRE10。没有对本轮新增 diagnostic probe 之外的产品固件提交验证；不声称 Host CTest、nRF Clean Build 或真实无线验收在本轮重新通过。历史 PRE11/PRE12 测试结果仅按原报告保留。
