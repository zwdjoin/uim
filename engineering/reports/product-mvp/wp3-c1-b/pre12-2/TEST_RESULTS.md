# 测试结果

## 独立与联合验证

下表按实际双节点启动计数。成功要求双方 UART 的 done=1、failed=0、status=0 且 Robot 返回 0。0/456/1024 B 应用数据对应 56/512/1080 B Core 帧。表内仅使用正常 ACK、CSMA-CA、CCA 配置，ALOHA 关闭。

| 模型与 HAL | 56 B | 512 B | 1080 B |
| --- | --- | --- | --- |
| 原模型 + 原 HAL，基线抽样 | 1/1 | 未测 | 未测 |
| 原模型 + 修复 HAL | 1/1 | 0/1 | 0/1 |
| TEMP 修复 + 原 HAL | 1/1 | 0/1 | 0/1 |
| TEMP 修复 + 修复 HAL | 10/10 独立启动 | 0/1 | 0/1 |

联合版本另一次连续运行完成 20/20 轮 56 B 往返。此项只有一次启动，不能计为 20 次独立重复。两项大包均未满足 10 次成功验收。56 B 交付成功不证明 ACK 成功。带插桩的 56 B 样本观察到 ACK 超时和 ACK_ARM_RETURN=0，仍完成 Core/UDP 交付。

## 失败证据

联合版本两种大包的 trace 均只有 FRAG1，未完成 FRAGN 重组。ACK_GENERATED 和 ACK_SUBMIT 后出现 ACK_ARM_RETURN=0，发送端记录 ACK_TIMEOUT 和 TX_ERROR。诊断 HAL 额外采集 CAPTURE3、CC1、RADIO 状态和 TXREADY。512/1080 B 的 B 节点分别记录 timer_now=2032285/2022575、ramp_cc1=130、radio_state=0、txready=0。源码对应错过可用窗口后的失败分支。该计数不能直接视为处理耗时。采样发生在失败判断之后，插桩可能影响时序。日志中未采集的 ppi_chen/eep/tep/ch 零值无证明意义。

仅作诊断的 S34 TIMER/PPI/EGU/RADIO 候选与 TEMP 合用后，观察版 HAL 的 512/1080 B 各有 1/1 双向交付，双方有 FRAG1、FRAGN 和完成重组，记录 ACK_TX_COMPLETE 与 ACK_RX_COMPLETE。该组合改动多个模型，不能唯一归因或作为正式通过依据。原 HAL 在同一诊断模型下两次尝试均失败或运行器失败。另一次修复 HAL 1080 B 诊断成功，512 B 运行器失败。部分 RADIO 记录达到容量上限，成功样本不能证明完整逐帧 ACK 轨迹。

## 构建与回归

- Host CTest 73/73 PASS。首次构建缺 OpenSSL 头文件，添加本机 include 路径后通过。
- nRF52840 Core-only clean build PASS，包含最终 HAL 提交的独立干净构建。按照现有 CI 流程，在隔离 Zephyr 副本应用 PRE6 补丁后再次构建 Core-only 和 PRE6 固件，ELF/HEX/MAP 存在且 nm 无未解析符号。原 Zephyr 保持不变。
- 修复 HAL 的 12 个无线固件构建均通过，覆盖 A/B、三个尺寸及 TRACE ON/OFF。具体大小、配置与 SHA256 见 evidence/LOCAL-BUILD-ARTIFACTS.json。
- HAL 生命周期 11 场景及 1000 次循环通过 ASan/UBSan。TEMP 6/6，RADIO 加 TEMP 24/24。工作队列原模型断言 FAIL，TEMP 修复 PASS。
- GitHub Actions 未针对本地提交运行。未推送，不能给出远端 CI PASS。已执行上述本地相关 CI 步骤，完整远端工作流仍未验证。

诊断 S34+TEMP 成功样本中，512 B 双方各记录 1 个 FRAG1、5 个 FRAGN 和 1 次完成重组。1080 B 双方各记录 1 个 FRAG1、10 个 FRAGN 和 1 次完成重组。A 端分别记录 4 次 ACK_RX_COMPLETE，并与 B 端生成的 DSN 观察值相符。DSN 会回绕，匹配集合只能提供辅助证据。详细计数与丢失边界见 evidence/TRACE-SUMMARY.json。原模型联合版本的大包样本各有 1 次 ACK 超时和 1 次 TX_ERROR，B 端各有 1 次 ACK_ARM_RETURN=0。未插桩运行无法提供逐帧计数。
