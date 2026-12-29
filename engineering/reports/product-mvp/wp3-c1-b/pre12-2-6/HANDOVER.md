# PRE12.2.6 交接

状态 PARTIAL / BLOCKED。PR #141 保持 Draft / OPEN，未合并，PRE10 未启动。生产默认参数、UIM 通信代码、Core API/ABI、Wire Format、正式 Nordic HAL 和 Renode RADIO 未修改。真实双板 RF 和功耗为 BLOCKED_EXTERNAL_DEPENDENCY。

已修复实验路径中的 CCA 请求拒绝与真实 BUSY 混淆，并验证有界恢复。重组缓存和 RX 包描述符不足会放大交付缺口，具体证据见 REASSEMBLY_CACHE_ANALYSIS.md。cache4-pkt48 是实验配置。6/8、7/8、8/8 的双节点各 180/180 通过。未启用 pacing 的 6/8 混合负载为 0/30 全交付，8/8 为 29/30。6/8 加 pacing 为 27/30。多节点和时延目标仍未验收。

下一步先根据 PRE12.2.6 的失败轨迹区分实际信道竞争与仿真影响，明确业务时限、允许丢包率及公平性目标。现有标准 CSMA 预算耗尽可正常返回失败。若需要数据报级恢复，须另行确认产品架构与接口授权。真实板卡到位后开展 RF 和电流测量。

从 BASELINE.md 的版本和补丁步骤复现。pre12_2_6_multinode.py 使用独立接收线程与固定窗口，pre12_2_6_repeat.py 运行双节点重复。pre12_2_6_multi_summary.py、pre12_2_6_performance.py 和 pre12_2_6_power.py 生成汇总及估算。证据及配置见 evidence.zip。最终 Head 与 CI 见 PR #141 描述。
