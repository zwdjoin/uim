# 证据索引

- experiment-metadata.json 记录源码、配置、ELF 与 DLL 的 SHA256，以及各基线提交。文件路径为本地实验路径，产物未纳入 Git。
- patches/model-series.patch.gz 是隔离模型逐提交补丁，trace-overlay.patch 是附加观测和显式故障注入。
- raw-evidence.tar.gz 中的 accept-basic-head 保存最终模型 6 次成功与第 7 次失败。
- 归档中的 accept-basic-v2 和 accept-skew-crc 使用不同的中间 DLL，不能作为最终验收。
- 归档中的 trace-success-0-01、02 及同名 CSV 保存成功和失败。名称中的 success 仅为历史脚本前缀。
- 归档中的 trace-fault 与 trace-fault-observe 保存受控丢 ACK 的运行。kind 509 代表主动注入。
- 归档中的 trace-observe-456、1024 保存观测固件的分片与 ACK 记录。trace-counts.json 为模型事件离线统计，DSN 匹配是候选关联，不能替代 HAL 最终接受回调。
- 归档中的 workqueue-head、evidence/final-overlap-tests.log、ppi-edge-before/after 日志为专项验证。
- 归档中的 min-radio-results 和 min-radio-v2-results 保存最小 Robot 尝试的失败。前者无 CPU 的机器时间未按预期推进，后者 CPU 启动后中止。随后用单元测试 ShouldRespectHalfDuplexAfterClearChannel 验证半双工限制，未模拟完整 RF。
- 归档中的 retry-candidate-repro.log 为原 Zephyr 函数及内存中候选分支的桩测试结果。reproduction/retry-candidate-repro.py 接受 Zephyr 源目录作为参数，生成临时测试程序。
- 所有压缩证据原始内容的 SHA256 和长度在 evidence/UNCOMPRESSED_MANIFEST.json。SHA256SUMS 校验仓库内文件。

复现通信脚本需要现有 Renode 构建、固件和历史 control.robot/config.ini。将 UIM_LAB 指向实验目录并设置 UIM_RUNTIME 与 UIM_RUN_SUFFIX，按 reproduction/run-acceptance.py 的阶段参数运行。输出目录必须不存在。原始测试日志以 gzip 无损压缩保存。

解包命令为 `tar -xzf evidence/raw-evidence.tar.gz -C <已有空目录>`。先执行 `shasum -a 256 -c SHA256SUMS`，再按 UNCOMPRESSED_MANIFEST.json 校验归档成员。离线统计可使用 reproduction/summarize-traces.py。
