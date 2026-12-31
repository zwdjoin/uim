# PRE12 MAC ACK 与 6LoWPAN FRAGN 联合根因定位

## 结论

状态：**ROOT_CAUSE_UNCONFIRMED（真实硬件/未插桩产品根因）**。PRE11 的 Renode 诊断运行已把共同失败点定位到 Nordic HAL 的 ACK arm 过晚路径，但不能证明同一故障存在于未插桩固件或真实 nRF52840。

对 PRE11 这组已记录的 Renode 运行，可以作出更窄的高置信结论：

1. 每个需确认的单播 UIM 数据帧都进入 MAC TX；接收端收到该帧，ACK 生成器按收到的 DSN 创建 ACK，随后 `nrf_802154_trx_transmit_ack()` 返回 `false`。没有 ACK TX start/completion 或发送端的匹配 ACK RX，发送端最终报告 `NRF_802154_TX_ERROR_NO_ACK`（值 5）。
2. 对 512 B/1080 B 数据报，发送的第一帧是 ACK-requested FRAG1。第一帧的 MAC 发送返回非零后，Zephyr 的同步 6LoWPAN 发送循环立即返回；下一轮 `ieee802154_6lo_fragment()` 没有机会构造 FRAGN。故本轮没有证据支持“FRAGN 已生成但在队列/无线中丢失”；源码控制流与观测共同支持 **FRAGN 未生成、未提交**。
3. 在匹配的 HAL 源码常量下，ACK arm 的早退条件 `delay_us <= TXRU_TIME + EVENT_LAT` 不成立：`ACK_IFS=192 us`，而 `TXRU_TIME + EVENT_LAT = 40+23=63 us`。返回 false 对应后续 timer/PPI 路径没有观测到 RADIO `TXRU` 或 `TXREADY`。HAL 的该失败清理路径明确注释为 PPI ACK TX 设置过晚，ACK 不会再触发。

这解释了为何 56 B 未分片数据可在 Renode 中完成双向 UDP/Core 交付，同时 MAC ACK 失败：HAL arm 失败后仍将已收到的数据帧通知上层。对大数据报，同一首片 ACK 失败发生在 FRAG1 后，使串行分片发送在进入 FRAGN 构造前中止。

尚未确定的是 **为什么** PPI deadline 在该运行中错过：PRE11 的 ACK trace wrapper 会在紧邻 ACK arm 的 ISR 路径取得 spinlock、读取 cycle/RADIO 寄存器并记录事件；Renode RADIO 又使用简化的瞬时 ramp-up/CCA 模型。trace-off 56 B 日志只记录应用 `done=1`，没有 ACK 阶段证据。现有材料不能区分诊断探针的时序影响、Renode TIMER/PPI/RADIO 行为差异或未插桩程序的实际状态。因此不能宣布无线产品根因，也不能外推为真实硬件缺陷。

## 调查基线与范围

- GitHub `main` 与本调查工作树：`f18458174fe6a67eb1971c1abcc0fe604eb14b92`。此前本地 `origin/main` 落后 4 个提交；fetch 后与 GitHub 当前 main 一致。调查位于独立 worktree `investigation/wp3-c1-b-pre12-joint-root-cause`。
- PR #139 已由 squash merge 合入，合并提交 `146ca52b8d0cc0b6c059546bcfda9061988604ae`，PR head `4383ee7fe01fa90ad3aab007d2d62f300800383e`。PRE11 证据现位于 main。
- UIM 根工作树已有未提交 HANDOVER/PROJECT_STATUS 修改及其他 worktree 目录；全部保留。本调查没有修改它们或 PRE11 worktree。
- Zephyr `v3.7.0` checkout `36940db938a8f4a1e919496793ed439850a221c2` 与 Nordic HAL checkout `ab5cb2e2faeb1edfad7a25286dcb513929ae55da` 均为只读核对；没有源码变更。
- 本轮未重新运行固件或模拟器；依据是 PRE11 九组重复日志、原始 A/B UART、固件/配置哈希及 Zephyr/HAL 源码。没有运行额外 target-side probe，避免再改变 ACK turnaround 时序。
- 不修改 UIM、Zephyr、Nordic HAL 或 Renode 产品/模型源码；不改 ACK、CSMA-CA、重试、fragment 算法、API/Wire Format；不创建修复 PR、不合并。

## 证据绑定

PRE11 9 次 trace-on 运行（56/512/1080 B 各三次）均报告 `observed_trace_complete=true`，各 ring `dropped=0`。所有 trace-on 运行中，捕获到的每条 ACK-requested 业务帧都没有形成成功 ACK chain；512/1080 B 各运行只存在 FRAG1 TX/RX。9/9 是 instrumentation 记录完整性，不是通信通过率。

| 运行 | MAC/ACK 事实 | Fragment/交付事实 |
|---|---|---|
| 56 B final3 | A→B DSN 132、B→A DSN 213；两向 FCF 都含 ACK request。接收端分别生成匹配 DSN ACK（`02 00 84`、`02 00 d5`），arm 均 false；两端发送均以 error 5 结束。 | 不分片；两向 UDP/Core 收发仍完成。 |
| 512 B final3 | A→B FCF `0x9861`、DSN 146、MAC frame length 118；B ACK bytes `02 00 92`、arm false；A timeout/error 5。 | B 收到 FRAG1：size 560、tag 1、offset 0、输入 109 B、dispatch verdict `NET_OK`。没有 FRAGN 或重组完成。 |
| 1080 B final3 | A→B FCF `0x9861`、DSN 189、MAC frame length 118；B ACK bytes `02 00 bd`、arm false；A timeout/error 5。 | B 收到 FRAG1：size 1128、tag 1、offset 0、输入 109 B、dispatch verdict `NET_OK`。没有 FRAGN 或重组完成。 |

repeat1/repeat2 与 final3 的同类结果一致。56 B 的双向周期来自不同节点本地 `k_cycle_get_32()`，不能跨节点相减或当作同步时钟；链路关联依据 run、frame/DSN、message/datagram identity，不依赖时间戳。

## 调用链与状态转换

### ACK 请求到失败回调

1. UIM IPv6 UDP send 将数据交给 Zephyr socket/net stack；该调用成功只表示 UDP 栈接受数据，不表示 radio/ACK/远端 Core 已交付。
2. Zephyr `ieee802154_send()` 构造 MAC frame，并调用 `ieee802154_radio_send()`。捕获到的 UIM 单播数据帧 FCF 为 `0x9861`，其中 ACK-request 位为 1；PAN `0xcafe`，短地址 0001→0002，DSN 分别由各帧实际记录。
3. Node A 的 MAC TX 经 CCA-clear/backoff 后进入 RADIO TXEN/TX start，捕获到 `TX_FRAME_COMPLETE`。这只证明无线帧发射流程到 END，不等于 MAC TX 成功或 ACK 已收到。
4. Node B 收到完整 FRAG1/未分片帧。Nordic HAL 的 auto-ACK 条件均已满足：frame filtered、parse valid、ACK request bit set、auto-ACK enabled；`ack_generator_create()` 返回非空，并产生 DSN 匹配的 3-byte immediate ACK。
5. `nrf_802154_core.c` 将 HAL state 置为 `RADIO_STATE_TX_ACK`，调用 `nrf_802154_trx_transmit_ack(..., ACK_IFS)`。PRE11 wrapper 记录真实 bool 返回 `false`；因此无 ACK TX-start/TX-completion callback。HAL 切回 idle 并仍向上层通知已收到的数据 frame。
6. 发送端未观察到 ACK RX/DSN match，ACK timeout 后 Nordic HAL callback 报 `NO_ACK=5`；Zephyr nRF driver 将其映射为 `-ENOMSG`。

### 6LoWPAN FRAGN 是否生成

`ieee802154_6lo_encode_pkt()` 先压缩 IPv6 packet 并初始化 fragment context。`ieee802154_send()` 每轮只调用一次 `ieee802154_6lo_fragment()` 构造当前 frame；offset=0 构造 FRAG1，后续 offset 才构造 FRAGN。发送首片后它同步调用 `ieee802154_radio_send()`。nRF driver 对 ACK timeout 返回非零后，`ieee802154_send()` 在 `ret` 检查处立即 return，while loop 不进入下一轮。因此本次发送中 FRAGN 未调用构造函数，也未进入 radio TX。

PRE11 `FRAG1_TX` 是离线 parser 从已记录的 MAC TX frame bytes 推导的；`FRAG1_RX` 来自测试 hook 包装接收侧 `ieee802154_6lo_reassemble()`。该 hook 不记录 outbound fragment-constructor invocation。因而“FRAGN 未构造”的证据由同步源码控制流 + 首片 TX error 组成；不是仅以接收端缺 FRAGN 反推发送端没生成。

## ACK arm false 路径

Nordic HAL `nrf_802154_trx_transmit_ack()` 在设置 Timer/PPI 后确认是否已经进入 `NRF_RADIO_STATE_TXRU` 或 `EVENTS_TXREADY`。源代码 false 清理路径的注释写明：PPI_TIMER_ACK 设置得太迟，ACK transmission 未触发且以后也不会触发；随后清除 PPI/FEM、关闭 timer，且不会调用 ACK start/completion callback。

PRE11 的实际参数来自相同 HAL source revision：`ACK_IFS=TURNAROUND_TIME=192 us`，`TXRU_TIME=40 us`，`EVENT_LAT=23 us`。因此 `delay_us <= TXRU_TIME + EVENT_LAT` 的第一种 false 路径被常量排除；观测的 false 来自 timer/PPI/radio-ready 检查失败路径。现有 trace 未记录 timer CC 值、TRX internal state、PPI 通道状态，不能再区分 PPI compare 已过期、模型事件传播/状态读取差异或额外 ISR latency。

## 竞争假设矩阵

| 假设 | 支持证据 | 反对/限制 | 判定 |
|---|---|---|---|
| H1 ACK arm/接收窗口状态导致 NO_ACK | 9 次 trace-on 中目标 ACK arm 都返回 false；无 ACK start/completion/RX；静态常量排除“ACK_IFS 太短”早退，命中后续 PPI/RADIO-ready false 路径。 | 仅有 Renode 且被插桩运行；具体 PPI/Timer 状态未记录，不能外推硬件。 | **Renode proximate cause 已定位，高置信；未插桩/硬件 root cause 未确认。** |
| H2 TX completion/callback 生命周期阻止 FRAGN | first FRAG1 radio frame completion 后 ACK timeout/error；Zephyr 同步发送函数在任何非零发送返回时立即退出。 | 没有 callback race 或内存生命周期损坏证据；所见是正常错误传播。 | **作为 FRAGN 下游阻断机制确认；不是独立 callback bug。** |
| H3 CCA/CSMA-CA 未完成导致首片不发送 | Trace 中有 CCA busy、backoff、clear；目标 TX 在 clear 后实际 start/end。 | 对实际目标帧，失败发生在 frame complete 之后的 ACK 阶段。 | **不支持为本次首片失败的直接原因；CCA busy/retry 行为不作完整验收。** |
| H4 Renode RADIO 与 HAL timing 语义差异 | `NRF52840_Radio.cs` 省略物理 ramp-up，并按在空中的 frame presence 简化 CCA；HAL ACK 路径依赖 Timer/PPI/ramp-up/TXREADY。运行源 checkout 的 Host/Infrastructure gitlink 也不完全一致。 | 仍需要同固件模型对照或真实硬件事件证据，不能仅凭模型源码宣称模型 bug。 | **未排除，置信度中。** |
| H5 独立 6LoWPAN FRAGN 算法 bug | 未观察到 FRAGN/完整重组。 | 首片 `radio_send` 错误后，源码不会再调用 fragment constructor；因此当前运行没有执行 FRAGN 构造/发送路径。 | **作为当前缺失 FRAGN 的直接原因证据不支持；FRAGN 编码仍未测试。** |
| H6 TX queue/buffer/refcount 耗尽 | 大包未完成传输可能让人怀疑资源。 | 首 FRAG1 已实际发射并到达 B，HAL 明确报告 NO_ACK 而非 NO_MEM；ring 无丢失，栈有剩余。Zephyr 该片段路径是同步发送，不存在尚未入队的 FRAGN radio queue。 | **不是首片失败的证据支持原因；ACK 修复后后续片资源仍未知。** |
| H7 PRE11 instrumentation 改变 ACK timing | ACK arm wrapper 紧贴 deadline ISR 路径，记录时持 spinlock、读 cycle/多个 RADIO registers、复制 ACK bytes；frame/ACK wrapper 多次介入。 | trace-off 对照只打印应用 done，不含 ACK 结果，不能证实或否定影响。 | **未排除，置信度中。** |

## 最小修复建议（不实施）

目前不建议直接修改 ACK 或 6LoWPAN 生产源码。若判别实验确认仅 Renode PPI/TIMER 模型差异，则修复应落在 Renode test model/测试执行器的精准仿真语义范围，先独立授权；若 trace-off 同样在真实 Nordic HAL 源码路径错过 PPI deadline，则先根据 Timer/PPI/GPIOTE 实测定位最小条件，再另行申请产品通信源码修改授权。FRAGN 算法只有在首片 MAC ACK 成功后仍失败，且独立 fragment harness 证明 offset/size/tag 错误时，才有依据提出单独修复方案。

PRE11 仍 PARTIAL/BLOCKED，PRE10 仍 BLOCKED；本报告不改变正式 REQ/TC/DAG/Gate/M0/M1，也不启动任何产品修复。
