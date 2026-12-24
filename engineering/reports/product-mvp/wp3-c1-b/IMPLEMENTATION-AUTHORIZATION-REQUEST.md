# WP3-C1-B 产品实施授权申请（草案）

**状态：待维护者明确批准。本文件本身不授予实施权限。**

## 目标

在 UIM main 当前 IPv6 UDP Adapter 之下接入 Zephyr 原生 IEEE 802.15.4 + 6LoWPAN，验证两个 nRF52840 Zephyr 节点通过单跳无线链路双向传递真实 UIM Core Messaging v1 frame，包括最大 1,080 B frame 的分片/重组。

## 建议授权参数

- 有效期：建议自批准日起 14 个日历日，不自动续期。
- 产品功能 PR：建议最多 3 个，若形成更少的独立交付不强行拆分。
- Agent：默认 1 个，单主会话、串行开发、独立 worktree。
- 写入路径：platforms/zephyr/** 的最小网络 profile/sample 接入；tests/platforms/zephyr/** 及本阶段专属验证 harness/config；engineering/reports/product-mvp/wp3-c1-b/**、HANDOVER.md、PROJECT_STATUS.md 的证据和恢复记录。
- 每个 PR 独立技术 review、精确 Head 必需 CI 成功、正常合并；macOS skipped 不计成功。

## 前置条件和阶段门

1. 实施前重新读取最新 main、Issue、工作树和当前依赖。
2. 沿用 Zephyr v3.7.0/SDK 0.17.4，除非维护者另批版本变化；Renode outer tree、Infrastructure tree、resources 和实际加载 assemblies 精确锁定。
3. **无线验收前置门：**默认 MAC ACK 路径需取得实际双节点正面证据，包括 ACK 生成、匹配 ACK 接收和 Zephyr TX 成功；CCA busy/clear 由实际 medium 活动观察。不能通过关闭 ACK、ALOHA、伪造状态或 loopback 解除此门。若依赖 WP3-A/Renode 的超范围改动，停止受影响验证并单独申请。
4. 第一版只声明单跳静态 Peer；默认 1 个并发 6LoWPAN reassembly context，最大 Core frame 逐个发送。扩大并发前证明 pool/headroom。

## 建议允许范围

- Zephyr native 6LoWPAN/IPv6/UDP profile 与现有 UIM UDP Adapter 集成。
- 固定双节点 link-local endpoint/Peer 配置。
- platform-only 测试、test instrumentation、资源报告和文档。
- 最大 UIM frame fragmentation/reassembly 及缺片/超时/pool exhaustion 验证。

## 不请求授权的范围

- 修改 core/**、include/uim/**、Core API/ABI 或 Wire Format。
- 修改 UIM UDP Adapter 既有发送确认语义、引入应用层重传、端到端 ACK 或可靠交付协议。
- 修改 Zephyr nRF5 driver 或 Renode RADIO/Infrastructure。
- 关闭 MAC ACK、采用 ALOHA 作为验收配置、绕过 CCA/CSMA-CA。
- 真实板烧录、现场 RF、量产密钥/认证、多跳/Thread mesh、WP3-C2/C3。
- 修改正式 REQ/TC/DAG/Gate/M0/M1 状态。

## 验收摘要

- clean nRF52840 build/map 和精确 .config。
- 双个真实 Zephyr/Core nodes、静态 IPv6 endpoints、双向 56/512/1080 B Core frames。
- 最大 frame 捕获实际 FRAG1/FRAGN、重组及逐字节 Core DeliverAt 证据。
- 默认 ACK required、native CSMA-CA，正面 ACK、CCA clear/busy 和 retry evidence。
- 缺片 timeout、pool/cache exhaustion、peer down/up、关闭及资源回收可复现。
- RAM 用非重复口径评估；静态 link reservation 保持在历史建议上限 209,715 B 内并报告至少 52,429 B reserve；这不是新增正式 Gate。Whole-system runtime RAM 无完整观测时继续 UNKNOWN。
- Renode 结果只代表 emulator；无板时物理 nRF52840/RF/power 标记 DEFERRED。
- 详见 DESIGN.md §12–14 与 BACKLOG.md。

维护者决定：批准 / 修改后批准 / 暂缓 / 不批准。批准后将准确决定和期限写入权威 Issue；之前不得开始产品实施。
