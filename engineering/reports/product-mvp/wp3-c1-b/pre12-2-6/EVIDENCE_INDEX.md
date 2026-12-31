# 证据索引

- BASELINE.md 记录代码、工具链与补丁来源。patches/ 保存可重放的 Zephyr 实验补丁，原有 PRE6 Socket 补丁保持不变。
- ROOT_CAUSE_REPORT.md、CCA_ERROR_SEMANTICS.md、RADIO_SCHEDULING_ANALYSIS.md 记录错误传播、状态采样及未证实的假设。
- FRAME_CORRELATION.json、REQUEST_TRACE.json 保存失败帧候选关联和请求轨迹。哈希关联存在碰撞及重传歧义。
- MEASUREMENTS.json 汇总逐轮与逐节点结果。PERFORMANCE.json 保存时延分布。统计定义见 LATENCY_ANALYSIS.md 和 MULTI_NODE_FAIRNESS.md。
- evidence.zip 保存原始串口、测试输出、构建日志、配置及包内 SHA256SUMS。build-artifacts.json 描述本地 ELF 的大小、哈希与构建版本。ELF 未提交到 Git，需按对应配置重建。
- 外层 SHA256SUMS 校验仓库中的报告、补丁及证据包。包内 SHA256SUMS 校验解压内容。原始日志中的绝对路径用于追溯本地运行。
- 无探针、带探针和不同 Zephyr 阶段结果需分开解读。遗漏实验配置的早期多节点结果保留作排障记录，不能计入候选成绩。
- REVIEW.md 记录独立代码与补丁复核范围。最终提交 SHA、CI 和交付复核绑定信息见 PR #141 描述。

- MULTI_SUMMARY.json 提供固定窗口逐节点交付、等待和吞吐。POWER_ESTIMATE.json 为情景估算。MAC_SAMPLES.json 提供带探针逐节点计数和重组、池统计。
- 生成工具位于 tests/platforms/zephyr/c1b_diagnostics/tools/。pre12_2_6_collect.py、pre12_2_6_multi_summary.py、pre12_2_6_performance.py、pre12_2_6_power.py 和 pre12_2_6_trace_summary.py 的参数可通过 --help 查询。
- SHA256SUMS 使用仓库根目录相对路径。evidence.zip 内另有包内 SHA256SUMS，包含本轮失败和无效实验的日志。未提交 ELF 仅有构建描述，不能在干净克隆中直接校验 ELF 本体。
- MAC_SAMPLES.md 汇总带探针样本。pre12_2_6_trace_summary.py 生成 MAC_SAMPLES.json。
