# PRE11 无线成功路径诊断能力建设

## 状态

部分完成，产品无线验收保持 BLOCKED。基线为 `7d4e060928fa569fd92861b2fa59b488dd442e76`，工作位于独立 worktree `feature/wp3-c1-b1-pre11-diagnostics`。本变更仅新增测试专用固件、hook、离线解析和报告；未修改产品 Core/API/Wire Format、Zephyr 生产代码、Nordic HAL 源码或 Renode RADIO 行为。

## 已交付

- 统一 Core→UDP→6LoWPAN→fragment→MAC→TX Attempt→ACK sidecar 身份；关联不使用时间戳。
- 固定容量静态 Ring：Core 64、fragment 64、RADIO 128；输出 count、peak/count 和 dropped。
- 记录 ACK 生成、提交、HAL arm 调用/返回、TX start/completion、TX timeout、ACK RX/DSN、CCA/CSMA 和 RADIO 上下文。
- 接收方向保存 6LoWPAN FRAG1/FRAGN dispatch、tag、datagram size、offset、输入长度和 Zephyr dispatch verdict；不写 Zephyr 重组实现。
- 56/512/1080 B 双节点 Renode 测试各完成 3 次使用最终固件的诊断开启运行；56 B 另有诊断关闭对照。
- 离线完整性、跨层关联及状态分类测试 29/29 PASS（含诊断脚本回归）。

## 尚未满足的阶段验收

最终固件的九组 Renode 日志均无 Ring 丢失，`verify_capture.py` 的观测 Trace 完整性为 9/9；这不表示通信成功。模拟运行中 ACK arm 返回拒绝，未出现 ACK TX Start/Completion 或匹配 ACK RX。512/1080 B 各只观测到接收侧 FRAG1，没有 FRAGN、完整字节覆盖或重组完成事件。无 nRF52840 实体射频设备可用。故 ACK 成功路径、FRAGN 重组成功路径及真实硬件验证仍 BLOCKED，PRE11 不标记完成。

## 后续最小前置条件

1. 取得可重复的 ACK arm accepted→ACK TX Start→Completion→peer DSN match 证据（优先解决已记录的 Renode/平台 ACK 路径阻塞）。
2. 取得 FRAG1+FRAGN 接收、完整字节范围、Zephyr 重组完成及 UDP/Core 交付证据；覆盖单/多 FRAGN、乱序、重复、缺片与超时。
3. 在可用 nRF52840 双节点环境采集硬件证据，单独区分真实 RF 与 Renode。
4. 独立 Review、CI 与 PR 验收完成后，再评估 PRE10 启动条件。
