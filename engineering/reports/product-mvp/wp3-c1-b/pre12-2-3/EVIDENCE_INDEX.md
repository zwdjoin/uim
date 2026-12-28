# 证据索引

- series-results.json 保存 30 次会话命令、双端结果、ELF 和运行库 SHA。
- evidence/series 每次运行保留原始 A/B UART、过滤模型 CSV 和容量摘要。trace-counts.json 是离线候选计数。
- supplement-results.json 与 evidence/supplement 保存无 trace、反向及连续交换结果。
- evidence/l2 保存实际 L2 测试、上游套件、判别探针和 TEMP 输出。重复 FRAG1 探针预期失败。
- evidence/observe-v2 保存逐片观察样本。evidence/tx-observe3 保存 CCA 和 TX 结果观察样本。观察器改变时序，不能用于替代主系列。
- build-artifacts.json 列出本地 ELF 文件大小及 SHA。ELF 未提交，干净 checkout 无法校验这些二进制。
- zephyr-l2-retry.patch 和 zephyr-rx-filter.patch 保存隔离源码修改。SHA256SUMS 校验本目录已归档文件。

Zephyr 版本 v3.7.0，实验 HEAD 7665c3ca0f634696a723883eab7368a2f2ff61e6。UIM 固件源基线 59cb2e8ee923e792098746b5b382c6b2fbe3cd81，后续提交为测试工具及文档。SDK 0.17.4。Nordic HAL 8557f8ca91dcacc1f657446b42e8ae16cd4bc6aa，CMSIS 4b96cbb174678dcd3ca86e11e1f24bc5f8726da0，mbedTLS 2f24831ee13d399ce019c4632b0bcd440a713f7c。模型 trace 运行库 SHA256 5864547a9b0602ac30fa25e0c1b9a0d8c75362ed6772d2289e5f68391a181d2e，未插桩运行库 96c2f5d8a658ae40fb70b567b2fed324c14794928c91013f271ec91219beba3e。

本地绝对路径记录在运行命令中，重现时需替换为对应安装路径。真实硬件未验证。

同时发送并丢 ACK 的补充运行见 sim-fault-results.json 和 evidence/sim-fault。
