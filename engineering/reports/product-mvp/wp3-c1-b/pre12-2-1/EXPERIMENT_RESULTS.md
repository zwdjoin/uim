# 实验结果

所有数字为双节点结果行均满足 done=1、failed=0、status=0 的次数。运行器退出 0 仅表示 Robot 等到结果行，不能替代交付判据。56/512/1080 B 为 Core 帧大小，对应应用负载 0/456/1024 B。

| 环境 | 56 B | 512 B | 1080 B |
|---|---:|---:|---:|
| A 原始模型 | 1/1 | 0/1 | 0/1 |
| B TEMP 候选 | 1/1 | 0/1 | 0/1 |
| C S34 历史模型 + TEMP | 1/1 | 0/1 | 1/1 |
| D 时钟同步 | 1/1 | 0/1 | 0/1 |
| E 共享计数 | 1/1 | 0/1 | 0/1 |
| G PPI 组实验 | 1/1 | 0/1 | 0/1 |
| I TIMER/PPI 组合 | 1/1 | 1/1 | 1/1 |

A/B/C 使用相同正常 HAL 固件。C 的历史 S34 DLL 单独复核中 512/1080 B 各成功一次，无法保证与历史固件完全相同。D 的早期二进制后来被实验构建覆盖，结果 JSON 保留当时哈希，不能以现存二进制独立复验。E 等实验也只用于探索，不能作为最终修复证明。

## 正常固件与反转

相同 ELF、平台和配置，依次切换原始 A、候选 K、原始 A、候选 K。

| 次序 | 模型 | 512 B 交付 |
|---|---|---|
| 1 | A | 0/1 |
| 2 | K-complete | 1/1 |
| 3 | A | 0/1 |
| 4 | K-complete | 0/1 |

候选 K 正常固件另一次连续运行 4/5，因失败停止。带过滤 trace 的正常 512 B 六次为 5/6，最后一次运行器超时且 UART 为空。不同实验的诊断开销不同。未达到 10 次关键路径稳定成功，也未证明反转能稳定恢复。

## 诊断变体

历史 S34 + TEMP 的观察版在 512/1080 B 各有一次成功，双方分别记录 1 FRAG1 + 5/10 FRAGN。RADIO 记录有丢弃，不能证明逐帧 ACK 完整。候选 K 的观察版 512/1080 B 均失败且 B 仅见 FRAG1、ACK_ARM_RETURN=0。I 的 1080 B 观察版在部分 FRAGN 后失败。生成、提交、arm 和完成必须分别核对。

过滤 trace K 的 512/1080 B 各 3/3 交付，均使用诊断模型；正常 K 的失败说明这不能作为稳定成功证据。时钟争用探针变体 512 B 3/3，未记录 >=100 ms 争用；未复现原失败，不能排除锁风险。

## 记录范围

所有已落盘 results.json 和 UART、runner 日志见 evidence。中断且未写入 results.json 的运行不计入。完整 trace 文件压缩保留。仅用于定位的消融实验改变了模型，不能等同正式参数验收。历史 S34 预构建 DLL 与当前源码未作可重复构建等价证明。

## 全部运行索引

| 实验 | 交付 / 记录次数 | 运行器退出码 |
|---|---:|---|
| A-off-0 | 1/1 | 0 |
| A-off-456 | 0/1 | 0 |
| C-observe-1024 | 1/1 | 0 |
| C-observe-456 | 1/1 | 0 |
| D-timer-sync-1024 | 0/1 | 2 |
| D-timer-sync-456 | 0/1 | 0 |
| E-timer-counter-1024 | 0/1 | 0 |
| E-timer-counter-456 | 0/1 | 0 |
| F-observe-456 | 0/1 | 0 |
| F-trace-0 | 1/1 | 0 |
| F-trace-1024 | 0/1 | 2 |
| F-trace-456 | 0/1 | 0 |
| G-group-0 | 1/1 | 0 |
| G-group-1024 | 0/1 | 0 |
| G-group-456 | 0/1 | 0 |
| H-clock-only-observe-456 | 0/1 | 0 |
| J-normal-1024 | 0/1 | 0 |
| J-normal-456 | 0/1 | 0 |
| J-ppi-propagation-observe-456 | 0/1 | 0 |
| K-filtered-1024-1 | 1/1 | 0 |
| K-filtered-1024-2 | 1/1 | 0 |
| K-filtered-1024-3 | 1/1 | 0 |
| K-filtered-456-1 | 1/1 | 0 |
| K-filtered-456-2 | 1/1 | 0 |
| K-filtered-456-3 | 1/1 | 0 |
| K-filtered-normal-456-1 | 1/1 | 0 |
| K-filtered-normal-456-2 | 1/1 | 0 |
| K-filtered-normal-456-3 | 1/1 | 0 |
| K-filtered-normal-456-4 | 1/1 | 0 |
| K-filtered-normal-456-5 | 1/1 | 0 |
| K-filtered-normal-456-6 | 0/1 | 1 |
| K-observe-1024 | 0/1 | 0 |
| K-observe-456 | 0/1 | 0 |
| K-repeat-456 | 4/5 | 0, 0, 0, 0, 0 |
| K-trace-1024-1 | 1/1 | 0 |
| K-trace-1024-2 | 1/1 | 0 |
| K-trace-1024-3 | 1/1 | 0 |
| K-trace-456-1 | 1/1 | 0 |
| K-trace-456-2 | 0/1 | 1 |
| K-trace-456-3 | 1/1 | 0 |
| S34-historical-0 | 1/1 | 0 |
| aba-1-A | 0/1 | 0 |
| aba-2-K-complete | 1/1 | 0 |
| aba-3-A | 0/1 | 0 |
| aba-4-K-complete | 0/1 | 0 |
| ablation-456-F-radio-window | 0/1 | 0 |
| ablation-456-ablate-EGU | 1/1 | 0 |
| ablation-456-ablate-PPI | 0/1 | 0 |
| ablation-456-ablate-Radio | 1/1 | 0 |
| ablation-456-ablate-Timer | 0/1 | 0 |
| ablation-observe-EGU | 1/1 | 0 |
| ablation-observe-PPI | 0/1 | 0 |
| ablation-observe-Radio | 0/1 | 0 |
| ablation-observe-Timer | 0/1 | 0 |
| check-C-original-S34-1024 | 1/1 | 0 |
| check-C-original-S34-456 | 1/1 | 0 |
| check-H-ppi-timing-1024 | 0/1 | 0 |
| check-H-ppi-timing-456 | 0/1 | 0 |
| check-I-0 | 1/1 | 0 |
| check-I-1024 | 1/1 | 0 |
| check-I-456 | 1/1 | 0 |
| clock-contention-456 | 3/3 | 0, 0, 0 |
| matrix-A-0 | 1/1 | 0 |
| matrix-A-1024 | 0/1 | 0 |
| matrix-A-456 | 0/1 | 0 |
| matrix-B-0 | 1/1 | 0 |
| matrix-B-1024 | 0/1 | 0 |
| matrix-B-456 | 0/1 | 0 |
| matrix-C-0 | 1/1 | 0 |
| matrix-C-1024 | 1/1 | 0 |
| matrix-C-456 | 0/1 | 0 |
| observe-I-1024 | 0/1 | 0 |
| observe-I-456 | 1/1 | 0 |
| quantum-5us-1024 | 0/1 | 0 |
| quantum-5us-456 | 0/1 | 0 |
| test-D-timer-sync-0 | 1/1 | 0 |
| test-D-timer-sync-1024 | 0/1 | 0 |
| test-D-timer-sync-456 | 0/1 | 0 |
| test-E-counter-0 | 1/1 | 0 |
| test-E-counter-1024 | 0/1 | 0 |
| test-E-counter-456 | 0/1 | 0 |
| trace-ring-v2-1024 | 0/1 | 0 |
| trace-ring-v2-456 | 0/1 | 0 |
| verified-J-normal-0 | 0/1 | 1 |
| verified-J-normal-1024 | 1/1 | 0 |
| verified-J-normal-456 | 0/1 | 0 |
| verified-J-observe-1024 | 1/1 | 0 |
| verified-J-observe-456 | 1/1 | 0 |
| watch-normal-456-1 | 1/1 | 0 |
| window-1024 | 0/1 | 0 |
| window-456 | 0/1 | 0 |
