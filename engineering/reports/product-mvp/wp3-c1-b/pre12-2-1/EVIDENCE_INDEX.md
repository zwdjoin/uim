# 证据索引

- evidence/manifest.json 列出原始记录压缩文件和哈希，并对 gzip 内容记录解压后 SHA256 与字节数。
- evidence 各实验目录保存 results.json、原始 UART 与运行器日志。结果 JSON 记录 ELF、Infrastructure、平台和 Robot 哈希与命令。
- evidence/build-checks 保存专项测试与构建输出，包括首次触发链测试失败和修订后结果。
- evidence/workqueue 保存候选工作队列测试退出码、UART 和 Robot 输出。
- trace-ring-v2 与 K-filtered/K-trace CSV 的 gzip 文件保留观测记录及容量摘要。前后版本字段布局可能不同，参见 EVENT_TIMELINE 和插桩补丁。
- patches/verified 保存隔离候选提交及观察补丁。历史探索补丁有不同父提交，须按提交关系选择，不能整体依次应用。
- reproduction 包含运行脚本、Robot 和当时配置。配置含本机历史路径，复现时须在独立目录调整。
- SHA256SUMS 校验本报告目录中实际归档的文件。运行时 ELF、DLL 和构建目录位于本地 build/pre12-2-1 与 PRE12.2 构建目录，未提交二进制；干净 checkout 不能验证本地二进制本身。对应哈希记录在 results.json。
- 本次未能建立完整、可重复的成功路径与单一根因。原始模型、历史实验与候选仍保存在各自隔离工作树。早期 D 构建的二进制被覆盖，不能以现存文件核对该轮原始哈希。部分早期窗口 CSV 有并行写入风险，未作为可靠证据归档。
