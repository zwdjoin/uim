# 证据索引

- IMPLEMENTATION_REPORT.md 记录基线、范围与状态。
- HAL_FIX_REPORT.md 和 RENODE_TEMP_REPORT.md 记录独立修复。patches/ 保存可审查的独立源码差异。
- TEST_RESULTS.md 记录实际成功与失败次数。REVIEW.md 绑定独立修复提交。
- evidence/runs-*/results.json 保存每次命令、退出码、交付判断、事件计数和 ELF/DLL/平台哈希。各 run 下的 UART、runner 和 Robot XML 为原始输出的无损 gzip。Robot 成功仅表示捕获步骤结束，交付以两端 UART 为准。
- evidence/workqueue-*/ 保存工作队列对照。workqueue-assert-original 退出 1，workqueue-assert-temp 退出 0。较早的捕获型 Robot 只等待结果行，不能用其退出码判断功能通过。
- evidence/logs/ 保存构建、主机测试、TEMP 测试、诊断构建和历史校验输出。test-temp.log 是首次失败记录，test-temp-v2.log 为修正后的通过记录。
- evidence/LOCAL-BUILD-ARTIFACTS.json 记录本地 ELF 路径、大小、SHA256 与配置哈希。configs/ 保存对应 .config。ELF 和 DLL 本体未归档，需按对应提交重新构建。
- patches/diagnostic-ack-arm.patch 仅用于失败后观测，不能作为正式 HAL 修复。patches/diagnostic-S34-model.patch 为 PRE12.1 实验候选，包含多项模型行为变化，未进入正式 TEMP 工作包。
- tools/run-wireless.py 运行独立仿真会话并保存结果。tools/build-firmware.sh 构建角色和尺寸矩阵。tools/temp-workqueue 与 tools/temp-workqueue.robot 是 TEMP 系统测试。tools/continuous 是单次连续往返测试。tools/capture-uart.py 供硬件准备。
- SHA256SUMS 覆盖本报告目录中的文件，不包含其自身，也不包含外部构建产物。运行 `shasum -a 256 -c SHA256SUMS` 可核对。

S34 对照运行使用相同的观察版 ELF 与 TEMP，只替换包含多项变化的诊断模型。所有这些结果均为探索证据。普通联合运行使用 TEMP-only DLL fd95cc74906c1e42a99f9f00bbd2c9e26cc761ccf60d42199f9761f9dc8be814。S34+TEMP 诊断 DLL 为 12d294ee9b28b550265d446560396d80f16c4acc86d35b49b84594aac479c400。

本地复现需要可访问两个外部仓库的精确提交和 Host 子模块对象。可用 patches/ 在对应基线上重建差异。Host gitlink 指向本地 Infrastructure 对象，远程公开仓库不一定存在该对象。原始 PRE12.1 证据保留在原调查工作树，已重新验证 921/921。

evidence/TRACE-SUMMARY.json 由 tools/summarize-traces.py 从归档 UART 生成，包含 ACK、FRAG、Core 阶段与丢失边界。缺失 Trace 以 null 表示。DSN 集合匹配不能消除回绕与重传歧义。
