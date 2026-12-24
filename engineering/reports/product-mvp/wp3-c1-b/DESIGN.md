# WP3-C1-B：IEEE 802.15.4 + 6LoWPAN 双节点无线通信技术方案

状态：**设计稿，待维护者批准；不构成产品实施授权**

设计基线：UIM main 4eb155d90988a3a5187c0b7c5ee1df8946e104eb
日期：2026-12-24 UTC

## 1. 结论摘要

建议后续单独授权后，复用 Zephyr v3.7.0 原生 IEEE 802.15.4 L2、6LoWPAN/IPHC、IPv6、UDP 和 socket 栈。UIM 继续使用当前 IPv6 UDP Adapter、静态 Locator 到 IPv6 endpoint 映射以及单 Owner Runtime。不要新增 UIM 分片协议、第二套 MAC、动态发现或多跳路由。

有两个必须保留的验收门槛：

1. **MAC ACK 尚未闭环。** WP3-A 默认 ACK 请求路径返回 Zephyr NO_ACK；WP3-C.0 报告也记录默认 ACK 失败。Renode Infrastructure Fork PR #3 仍 OPEN；模型级 ACK PSDU 测试不等于 Zephyr 自动 ACK 的双节点闭环。不得关闭 ACK、改用 ALOHA 或把 UDP/应用收包当作 ACK 通过。没有 ACK 成功证据时，C1-B 无线端到端验收只能是 BLOCKED/PARTIAL。
2. **最大帧重组会占用受限 RX pool。** Core 最大 frame 为 1,080 B；作为 IPv6 UDP payload 后，未压缩 IPv6 packet 为 1,128 B。按 Zephyr v3.7.0 分片算法，在两个 64-bit IEEE 802.15.4 地址、单 PAN 字段的 header 计算、无 MAC security 的 profile 下，预计需 12 个 6LoWPAN fragments。实际 FCF PAN-compression 位必须从帧捕获确认。默认重组 cache 只有 1 项；C0 实验配置 RX data pool 为 48 个 128 B buffers，而当前 Core sample 一般为 16 个。不能直接照搬 C0 的大 pool，须以 UIM Core + Radio 最终 clean link map、实际 pool high-water 和压力测试定值。

目标是双节点、单跳、静态 peer、双向完整 Core Messaging frame。当前无实体开发板不阻塞本次设计；未来硬件/RF/功耗验证须独立记录。Renode 只证明仿真模型下行为。

## 2. 权威边界与状态分类

- 当前 UIM main、实际源码、测试及已集成报告用于判断实现事实。
- WP3-A、C0 未合入实验材料用于定位风险，不能提升正式产品验收状态。
- Issue #120 现存维护者评论仅批准 C0 探针；本轮附件单独批准 C1-B 技术方案设计。C1-B 产品实施、修改 PR #112、修改 Renode 或 Zephyr driver 均未获本轮授权。
- 本方案中的“建议/拟议”是候选设计，不是已批准 REQ、TC、DAG、Gate 或验收状态。
- Zephyr 源码 checkout 为 tag v3.7.0、HEAD 36940db938a8f4a1e919496793ed439850a221c2；该 checkout 不是完全 pristine：include/zephyr/net/buf.h 和 subsys/net/buf.c 有 A.3 资源计数器未提交修改。本文使用的 IEEE 802.15.4 header、6LoWPAN fragment 与 reassembly 源文件对该提交无本地 diff；未用改动过的 buf 实现推导分片容量。

标签：FACT 为源码/报告事实；DERIVED 为协议或源码推导；PROPOSED 为建议；UNKNOWN 为当前证据不能确定。

## 3. 项目恢复与证据对账

### 3.1 GitHub 与本地基线

| 项目 | 当前核验结果 |
|---|---|
| UIM main | 4eb155d90988a3a5187c0b7c5ee1df8946e104eb，与 fetch 后 origin/main 相同 |
| PR #135 | MERGED，head 8bc5686d2b51b7daa8f6c080e4779d5c27537b64，merge 4eb155d90988a3a5187c0b7c5ee1df8946e104eb |
| PR #135 精确 Head CI | Ubuntu、Studio、Studio Browser、Zephyr Core-only、MCU crypto、product-batch、ASan/UBSan checks SUCCESS；macOS Bootstrap SKIPPED，不计通过 |
| PR #135 merge-commit push CI | Studio、Studio UI、Bootstrap structural checks、WP3-B Zephyr Core-only 均 SUCCESS |
| PR #135 formal GitHub reviewDecision | 空；此前独立本地 review PASS 不等同于 GitHub formal Review |
| PR #112 | OPEN，head e3b022213e959b30ee03d5efd01e87e4f8754f34；required checks SUCCESS，macOS SKIPPED；reviewDecision 为空 |
| Renode Infrastructure Fork PR #3 | OPEN，head 63fd8bfafbb1fdaba33d0b1d4086ccd246b44fc4；列出的 CI SUCCESS；未合入，reviewDecision 为空 |
| 本设计 Worktree | /workspace/uim-wp3-c1-b-design，branch docs/wp3-c1-b-architecture，基于上述 main，开始时干净 |

PR #133、#134 已合并，PR #135 将准确 RX/TX data-pool 历史峰值报告整合到 main。当前 HANDOVER.md / PROJECT_STATUS.md 顶部仍有旧的“#135 待 Review/CI/集成”快照；本设计提交只需在顶部添加当前状态并保留旧历史段落，不覆盖原始记录。

### 3.2 WP3-C1-A.2 当前实现（main）

- include/uim/core_messaging.h 定义 Messaging v1 header 56 B、payload 上限 1,024 B、完整 frame 上限 1,080 B。
- platforms/zephyr/src/udp.c 通过 IPv4/IPv6 UDP socket 传送一个完整 frame 对应一个 UDP datagram。IPv6 TX 查静态 Peer table；RX 校验 frame source locator 和完整 source IPv6 address/port/link-local scope，再进入 bounded RX queue。Owner service 调用 uim_core_runtime_message_deliver_at()。
- platforms/zephyr/include/uim/zephyr_udp.h 的 RX/TX queue 固定容量默认为 4，frame 每项最大 1,080 B；RX thread 另有 1,081 B 临时接收数组。C1-B 首选沿用 Adapter，不新增 Core 或 Wire Format 变化。
- Owner 将 Core frame copy 到 bounded TX queue 后消费匹配的 Core outbox ID；网络线程后续调用 zsock_sendto()。sent_to_socket 表示本地 socket/stack 接受，不表示 MAC ACK、远端 UDP 或远端 Core DeliverAt 成功。下层 sendto/MAC 完成错误能否反馈到 Core outbox 是既有语义边界；C1-B 不可把这个计数改写为可靠送达。
- platforms/zephyr/samples/core_boot/prj.conf 当前启用 IPv4、IPv6、UDP、socket、loopback 和 UIM UDP adapter；没有 IEEE 802.15.4 L2 或 NET_6LO。主线 loopback E2E 不是无线或 6LoWPAN 测试。
- UIM_ZEPHYR_UDP Kconfig 当前依赖 IPv4、UDP、sockets；C1-B 后续 profile 需保持 IPv4 build compatibility，并核实原生 802.15.4 配置可与该依赖并存。只能在获批的 Zephyr 平台配置范围内处理，不改 Core API。

### 3.3 历史无线证据

- engineering/reports/product-mvp/wp3-a/README.md：WP3-A 双节点 Zephyr/Renode 实验中，ACK-request profile 的 Zephyr TX 结果为 NO_ACK；成功的 no-ACK ALOHA/CSMA runs 不满足 ACK 验收。受控 CCA busy/release 没有完整证据。
- engineering/reports/product-mvp/wp3-c/WP3-C0-REPORT.md 位于未合入实验 worktree，不是 main 权威交付。该报告记录 default ACK required 下 Result: 5 / NO_ACK；禁用 ACK 与 CSMA、切换 ALOHA 后 opaque UDP payload 1080 B echo 可成功，但不是 UIM Core frame，也不满足无线验收。
- engineering/reports/product-mvp/wp3-a/evidence/wp3-a2/PROGRESS.md 的 CCA/ACK PSDU 模型测试只证明模型层传输；Zephyr 自动 ACK 未闭环。模拟器 CCA 只按 medium 中帧活动判断，不提供真实 RF energy/noise threshold。
- 当前 Fork PR #3 包含试验中的 RADIO 模型改动，未合入或取得正式 Review；其结果不替代当前主线模型或未来精确构建证明。

## 4. 方案比较

| 方案 | 复用/复杂度 | IPv6/6LoWPAN | ACK/CCA | RAM及可测性 | Renode/维护 | 结论 |
|---|---|---|---|---|---|---|
| A. Zephyr 原生 IEEE 802.15.4 L2 + 6LoWPAN + IPv6/UDP sockets | 复用已集成 UDP Adapter 下方 Zephyr networking；新增配置、静态 link/peer config、测试 | 原生 NET_6LO、IPHC、IEEE 802.15.4 FRAG1/FRAGN reassembly | 原生 nRF5 driver/native CSMA-CA/ACK-required；当前 Renode ACK 闭环未证明 | Pools、cache、stacks 可由 Kconfig/map 测量 | 版本锁可复现；无线模型缺口独立存在 | **推荐** |
| B. UIM 自定义 802.15.4 MAC/6LoWPAN/fragment adapter | 重做 Zephyr 已有链路层和 IPv6 适配语义 | 自行维护压缩/分片/重组 | 易误报 ACK/CCA、与 Zephyr driver 互斥 | 新缓存与生命周期难以受控 | 维护成本最高 | 不推荐 |
| C. OpenThread/Thread 或其他 mesh stack | 增加 Thread control plane、网络形成/路由；比直接邻居目标范围大 | 可提供 IPv6 over 802.15.4，但非当前最小方案 | 具体 ACK/CCA 与当前配置/模型仍要验证 | 新内存占用和 stack 需测 | 非现有已验证 path | 不作为 C1-B |
| D. Raw IEEE 802.15.4 socket + UIM 自定义 UDP/IP | 自建 IPv6/UDP、校验和、peer 及重组 | 不复用 native 6LoWPAN | 仍受 radio 模型限制 | 不易与现有 contracts 兼容 | 重复基础设施最多 | 拒绝 |

推荐配置方向（需 Zephyr v3.7.0 clean Kconfig 验证）：

    CONFIG_NETWORKING=y
    CONFIG_NET_L2_IEEE802154=y
    CONFIG_NET_6LO=y
    CONFIG_NET_IPV6=y
    CONFIG_NET_UDP=y
    CONFIG_NET_SOCKETS=y
    CONFIG_NET_L2_IEEE802154_FRAGMENT=y
    CONFIG_NET_CONFIG_IEEE802154_ACK_REQUIRED=y
    CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA=y
    CONFIG_NET_L2_IEEE802154_RADIO_ALOHA=n

保留项目所需 IPv4 build compatibility。WP3-C0 使用 channel 26、PAN 0xCAFE、ACK required、CSMA-CA、fragmentation enabled 作实验配置；正式 sample 仍须校验 board/法规/部署设置，不能从 Renode 假设真实无线频点合规。

## 5. 建议架构和数据流

    UIM Core A / Messaging
      -> existing Zephyr UDP Adapter (complete 56..1080 B frame)
      -> IPv6 UDP socket
      -> Zephyr IPHC + 6LoWPAN FRAG1/FRAGN
      -> native IEEE 802.15.4 MAC (CCA, CSMA-CA, per-frame ACK)
      -> nRF52840 RADIO / medium
      -> Node B MAC -> 6LoWPAN reassembly/decompression
      -> IPv6/UDP -> existing Adapter bounded RX queue + Owner wake
      -> Owner-only Core message_deliver_at()
      -> UIM Core B

TX sequence: Core message_send → Owner outbound_peek → Adapter copies one complete frame to its bounded TX queue → consume matching Core message ID → network thread calls sendto → Zephyr UDP/IPHC/fragmentation → each unicast PSDU CCA/CSMA/ACK → peer fragment reassembly → UDP receive → Adapter source/size validation and bounded queue → Owner wake → DeliverAt.

RX/Core delivery is owner-thread only; network/radio callback never calls Core APIs. Keep one Owner and existing bounded queues.

Protocol signals remain separate:

| Signal | Proves | Does not prove |
|---|---|---|
| MAC ACK for one PSDU | Neighbour MAC received that unicast PSDU and returned a matching ACK | Complete 6LoWPAN datagram, UDP delivery, Core delivery |
| MAC TX completion for a fragment | MAC driver finished that fragment under ACK/retry semantics | All fragments reassembled or an application response |
| UDP sendto acceptance | Local socket/stack accepted the datagram; confirm target error mapping | Peer RX or remote Core delivery |
| RX socket datagram | Zephyr completed IP/UDP processing and delivered a datagram | UIM Core accepted it |
| DeliverAt == UIM_OK | Remote Core accepted a complete frame into its bounded inbox | Application processed it |
| Correlated response consumed at source Core | End-to-end Core test completed for that case | General reliability/security guarantees |

One MAC ACK applies per eligible unicast MAC frame. A fragmented datagram can cause many ACK/retry exchanges. UDP has no delivery acknowledgment. This design adds no Core retransmission or reliability protocol.

## 6. IPv6 address and Peer design

1. Keep current static Locator → {IPv6[128], UDP port, scope} table and exact RX endpoint validation. Locator is not identity.
2. Assign unique IEEE 802.15.4 extended address per node. Obtain each link-local IPv6 address from the active Zephyr interface and configure exact endpoints in the other node’s static table. Do not hard-code a fabricated address or assume loopback scope behavior applies to radio.
3. Bind each adapter socket to its local link-local address and UDP port. For link-local sends set/verify actual Zephyr interface index as sin6_scope_id; validate source recvfrom interface/scope on RX.
4. Both nodes use same PAN/channel and distinct MAC addresses. Direct single-hop only; no border router or route discovery.
5. Keep IPv4 config/build path intact. No dynamic discovery, enrollment, cryptographic authentication, production keys, or multi-hop.

## 7. 1080 B UIM frame: IPv6 and 6LoWPAN sizing

### 7.1 Layer sizes

| Layer | Size / meaning |
|---|---|
| Core v1 wire header | 56 B |
| Maximum Core payload | 1,024 B |
| UDP application payload | one complete Core frame = 1,080 B |
| Uncompressed IPv6 packet | IPv6 40 B + UDP 8 B + 1,080 B = 1,128 B |
| IPHC/UDP compressed packet | Variable and smaller; depends on link-local endpoints, ports, fields and checksum mode; capture actual bytes |
| 6LoWPAN wire packet | compressed packet plus fragmentation headers; datagram size uses uncompressed-equivalent coordinates |
| IEEE 802.15.4 PSDU | max PHY packet 127 B including FCS; Zephyr IEEE802154_MTU is 125 B because FCS is excluded |

UDP checksum remains enabled. Do not infer checksum elision. There is no UIM-level fragmentation: 1,080 B stays one UDP datagram; Zephyr L2 fragments it.

### 7.2 Fragment count derivation

For two 64-bit link addresses, one PAN ID field in Zephyr's computed link header, FCF+sequence, no MAC security and no extra MAC IE, Zephyr v3.7.0 ieee802154_compute_header_and_authtag_len() computes 21 B: 3 B FCF/sequence + 2 B PAN + 8 B destination + 8 B source. Do not treat the FCF PAN-compression bit as observed: verify it in the outgoing FCF capture. IEEE802154_MTU is 125 B.

- After MAC header: 125 - 21 = 104 B.
- FRAG1 header is 4 B: 100 B remaining, rounded down to an 8-byte multiple = 96 B.
- FRAGN header is 5 B: 99 B remaining, rounded down to 96 B.
- Reassembly datagram size is 1,128 B (compressed packet length + hdr_diff in Zephyr context).
- DERIVED count: ceil(1128/96) = 12 MAC PSDUs. Final fragment has 72 B remaining in uncompressed-equivalent coordinates; first fragment wire bytes are reduced by IPHC header compression difference.

This is a sizing estimate for the stated link profile, not observed capture evidence. Short addresses, MAC security/MIC and other link options change capacity/count. The derivation is based on Zephyr v3.7.0 source: subsys/net/l2/ieee802154/ieee802154_frame.c function ieee802154_compute_header_and_authtag_len(); ieee802154_6lo_fragment.h functions ieee802154_6lo_requires_fragmentation() and ieee802154_6lo_fragment_ctx_init(); and ieee802154_6lo_fragment.c calc_payload_capacity() and ieee802154_6lo_fragment(). Before claiming the count, log actual ll_hdr_len, authtag_len, IPHC header difference, FRAG size/tag/offset, FCF PAN-compression bit and PSDU sizes from the final profile.

### 7.3 Reassembly and admission limits

- Zephyr v3.7.0 NET_L2_IEEE802154_FRAGMENT_REASS_CACHE_SIZE defaults to 1. Each cache entry owns one net_pkt plus chained net_buf fragments until success or timeout. With no unused entry, a new fragmented datagram is dropped. Reassembly timeout defaults to 5 s; C0 used 10 s.
- For the 12-fragment extended-address profile, plan for at least 12 simultaneously retained RX data buffers for one maximum in-flight datagram, plus normal RX/control reserve. At NET_BUF_DATA_SIZE=128 these slots reserve at least 1,536 B of data area; descriptors/alignment, net_pkt, queues and stacks are additional. Do not add them again if included in linker RAM.
- Current UIM Adapter RX/TX queues are four full frames each, independent of L2 reassembly. First profile permits one outstanding maximum-size receive reassembly. A second overlapping reassembly with cache_size=1 must be tested as bounded drop/capacity behavior; do not claim concurrent large reassembly support without sizing contexts and pools.
- C0 diagnostic used NET_BUF_RX_COUNT=48, NET_PKT_RX_COUNT=8, cache=1; it was opaque UDP, no UIM Core, and used generous stacks/heap. Not a production profile. Build combined UIM Core + radio from clean config and set pools only from map/high-water/fault evidence.
- Fragment loss, duplicate, reorder or timeout must never deliver a partial UDP datagram. Prove cache and RX pools return to baseline after successful and timed-out cases. ACKing each fragment is not full datagram delivery.

## 8. MAC reliability, CCA and error semantics

Required profile: ACK-required remains enabled; native Zephyr CSMA-CA enabled; ALOHA disabled. Record resolved Zephyr v3.7.0 retry/backoff Kconfig values in .config/manifest; defaults are references, not frozen product requirements. Zephyr’s MAC security option is experimental/incomplete; do not enable or claim confidentiality/authentication.

For each eligible unicast fragment, capture TX frame and sequence/fragment tuple, peer RX, ACK generation, matching sender ACK RX and successful completion. On failure capture retries and terminal NO_ACK. “ACK required”, request FCF bit, application RX or sendto return is insufficient.

CCA test must create controlled medium activity through the real radio/medium path, record BUSY while peer transmission is active and IDLE after release. CSMA evidence includes CCA attempts, backoffs, retries and transmit/drop result. A software BUSY flag alone is a unit test, not carrier-sensing acceptance. Renode does not model RF noise/energy threshold; future physical radio validation is required for that property.

Current Adapter consumes the Core ID after bounded TX queue admission; later sendto happens in another thread. Its sent_to_socket count is local acceptance. Keep counters for socket accepted, radio/MAC completion and receiver Core delivery distinct. If Zephyr reports later MAC errors only through log/event paths, do not claim reliable send. Core resend/ack is a new protocol and out of scope.

## 9. Resource and low-power budget

### 9.1 Existing values

| Measurement | Value | Interpretation |
|---|---:|---|
| nRF52840 physical RAM | 256 KiB = 262,144 B | Board capacity |
| WP3 recommended maximum RAM use | 209,715 B | Historical planning threshold (80%, rounded); not a newly frozen formal Gate |
| WP3 minimum reserve | 52,429 B | Historical complementary reserve |
| C1-A.2 IPv6 loopback product image | Flash 208,196 B; static RAM 138,720 B | Does not include IEEE 802.15.4/6LoWPAN profile |
| C1-A.3 measurement image | Flash 216,520 B; static RAM 150,368 B | Test hooks + exact pool instrumentation, not proposed product image |
| A.3 Renode pool peaks | RX 9/16 ×128 B; TX 16/16 ×128 B | Loopback profile; not radio reassembly |
| A.3 Renode stacks | Owner 5,368/8,192 B; UDP RX 4,032/6,144 B; net RX 352/1,536 B; ISR 216/2,048 B | Renode only, profile-specific |
| Whole-system runtime RAM peak | UNKNOWN | Static link size is not runtime high-water |
| Real nRF52840 runtime RAM/stack/pool high-water | DEFERRED | No physical board; maintainer approved deferral |

Treat 209,715 B as a historical recommended max link-reserved RAM for initial sizing, not proof of whole-system runtime peak. The C1-A.2 image is 70,995 B below that cap, but C1-B adds L2, packet pools, radio driver and stacks; headroom cannot simply carry forward.

### 9.2 Accounting rules

    Static linker RAM = .data + .bss + .noinit + static stacks/pools
    Runtime occupied RAM = reserved objects in use + bounded dynamic allocations
    Budget check = maximum bytes using one explicit, non-overlapping accounting method

- Do not add Zephyr pools, Adapter queues or stacks again if already included in linker map. Show component breakdown separately.
- UIM UDP RX/TX queues reserve 4 × 1,080 B each for frame bytes, before metadata/alignment; already part of linked image.
- C0 diagnostic has nonzero 8 KiB global heap and 48 RX/TX network buffers. Prefer bounded configured pools and zero general-purpose heap if compatible; otherwise cap and instrument it.
- For one in-flight maximum reassembly: F × (NET_BUF_DATA_SIZE + descriptor/alignment) + one retained net_pkt + ordinary RX reserve, F=12 under target link profile. Add outgoing packet/frame buffers and independent Core/Adapter pools without overlap.
- Record NET_PKT_RX/TX_COUNT, NET_BUF_RX/TX_COUNT, NET_BUF_DATA_SIZE, NET_RX/TX_STACK_SIZE, IEEE802154_NRF5_RX_STACK_SIZE, Owner/UDP/ISR/workqueue stacks from resolved .config + map. Zephyr net RX/TX thread defaults (1,500/1,200 B) are not validated sizes.
- Evidence: clean product ELF/map, packet/data pool current/max stats, ThreadAnalyzer/equivalent for all actual network/Owner/radio threads, and shutdown pool balance. Renode numbers are emulator evidence only.

### 9.3 Power

No power values are known or inferred from Renode. With two physical DKs, use calibrated PPK2/equivalent at documented supply. Measure board baseline/instrument overhead; separate idle, RX, TX, ACK success, CSMA backoff, retries/NO_ACK. Integrate charge for a fixed workload. Record board revision, firmware SHA, channel/TX power, peer distance/attenuation, supply, sampling rate, temperature and duration. Battery life also requires cell capacity, regulator efficiency, duty cycle and battery curve; no threshold is proposed here.

## 10. Renode feasibility and limits

| Capability | Evidence | Status |
|---|---|---|
| Two independent nRF52840 instances | Existing WP3-A/C0 experiments ran two Zephyr images/boards | Available topology |
| Zephyr native 6LoWPAN | Software stack; C0 enabled NET_6LO, fragmentation, IPv6 | Can run if model passes frames; not itself a radio model |
| IPv6/UDP loopback | C1-A.2/A.3 passes | Verified loopback only |
| IEEE 802.15.4 medium frame transfer | WP3-A/model tests | Partial; pin exact binary/tree |
| MAC ACK E2E | Zephyr ACK-required trials return NO_ACK; no 5-byte ACK observed in C0 logs | **Not reliable / blocks current wireless acceptance** |
| Model-level ACK PSDU | Fork PR #3 has model-level evidence | Does not prove Zephyr automatic ACK schedule/match/timeout/completion; PR open |
| CCA idle | Historical CSMA runs saw idle result | Partial |
| Controlled CCA busy/release | C0 lacks completed controlled repeats; model maps in-flight frame activity | Not accepted; no analog energy/noise threshold |
| 1080 B opaque UDP echo | C0 no-ACK/ALOHA diagnostic | Diagnostic only, not Core frame |
| 1080 B UIM Core frame over wireless + ACK | No verified run | UNKNOWN |
| RF loss, collision, range, power | No representative physical model evidence | Hardware required |

Before future Renode acceptance, pin outer Renode SHA, Infrastructure tree, resources SHA, Zephyr SHA, tools, assemblies and SHA-256; clean build and prove runtime assembly path/source. Model tests validate abstraction; firmware tests validate Zephyr/model interaction; neither is physical hardware proof.

Fallback evidence: Host two-node integration validates Core/UDP only; a qualified simulator/test double validates only control/fault paths; future two-board nRF52840 is required for real MAC ACK, CCA/RF, physical resource and power claims. None substitutes for a required wireless acceptance result.

## 11. Proposed implementation backlog (not READY / not authorized)

| ID | Slice | Dependency | Candidate paths | Acceptance outline |
|---|---|---|---|---|
| C1B-PRE | Radio/model gate | WP3-A/Renode authorization, outside C1-B code scope | No UIM code change proposed | Zephyr unicast ACK TX/RX/match and successful completion; controlled CCA busy/clear; exact pinned build. If unavailable C1-B E2E remains PARTIAL/BLOCKED |
| C1B-1 | Native Zephyr 802.15.4/6LoWPAN profile + small Core frames | PRE for wireless PASS | platforms/zephyr/sample config, tests/platforms/zephyr, existing harness | Clean target build; two actual Core nodes; static IPv6 peers; 56/512 B bidirectional DeliverAt; ACK required, CSMA-CA enabled, ALOHA disabled |
| C1B-2 | Maximum 1080 B Core frame fragmentation/reassembly | C1B-1 | Same platform/test paths; no Core/Wire/API change | Captured FRAG1/FRAGN; exact frame reassembly; success/timeout release; pool failure test |
| C1B-3 | Multi-peer, lifecycle, resource, stability closure | C1B-2 | Same platform/test and reports | At least two configured static peers; bounded concurrency; offline/restart; repeat; shutdown; resource budget; physical gaps labelled DEFERRED |

Use at most three product PRs only if three independently reviewable slices emerge. Prefer two if small-frame E2E and full-frame/resource closure naturally separate. One PR is valid if changes are inseparable. Do not create implementation branch until approval. Proposed write set and authorization are in companion documents.

## 12. Test and acceptance matrix

R means Renode/software emulator. H means future physical boards. Bind all runtime evidence to firmware, source and tool SHAs. Renode PASS never implies hardware PASS.

| ID | Environment/method/input | Expected result/evidence | Boundary |
|---|---|---|---|
| B01 Dual-node boot | R then H; two unique nodes, same PAN/channel | Both radios, interfaces, IPv6 and Core initialize; UART/config/firmware SHA | Boot alone proves no communication |
| B02 IPv6 endpoint | R/H; actual link-local+ifindex and static endpoints | Two-way UDP; exact source/scope accepted; bad port/scope/peer rejected | Endpoint is not authentication |
| B03 MAC ACK | R/H; ACK required, known unicast | Receiver emits ACK; sender captures matching sequence and successful completion | Required gate; no-ACK/ALOHA not pass |
| B04 CCA | R controlled medium; H controlled peer activity | BUSY during activity, IDLE after release; CCA event/register and driver result | Renode cannot prove analog energy threshold |
| B05 CSMA-CA | R/H; competing peer and controlled start window | Native CCA, backoff, retry and final result logged; no ALOHA | TX result is not Core delivery |
| B06 Small Core frame | R/H; complete 56 B and 512 B frames, both directions | Real Core send, peer complete datagram/DeliverAt, correlated response and bytes | Does not validate reassembly |
| B07 1080 B Core frame | R/H; 1,024 B Core payload | One full UDP/Core frame; real FRAG1+FRAGN; exact reassembly and byte comparison | Opaque UDP payload is not Core |
| B08 Bidirectional | R/H; two actual UIM Core instances | Each direction logs send, MAC outcomes, UDP RX and peer DeliverAt | A request or app echo alone is incomplete |
| B09 Continuous send | R/H; 100 correlated small/large frames per direction, initial window 1 | 100/100 Core deliveries each way; no unexplained duplicate/order/error | No broad reliability guarantee |
| B10 Fragment loss | R deterministic drop of selected FRAGN; H only with suitable setup | No partial delivery; timeout frees cache/pools | If model cannot inject loss, mark UNKNOWN |
| B11 Buffer exhaustion | R/H; bounded pool/context exhausted | Documented drop/error; no corruption/deadlock; resources recover | Do not enlarge without baseline |
| B12 Peer offline | R/H; peer stops, ACK+CSMA on | Finite retries/NO_ACK or explicit error; no false remote delivery | sendto != remote success |
| B13 Peer restart | R/H; same configured peer reboots | Static link-local endpoint works again; next correlated Core transfer passes | No discovery claim |
| B14 Multi-peer | R/H; two static peers sequentially, then overlapping fragment train | Peer mappings isolated; measured bounds enforced; overlap result matches documented limit | Cache=1 does not promise concurrent reassembly |
| B15 Long run | R/H; 1,000 bidirectional small/medium frames plus periodic max frame, bounded window | No unexplained failures/leaks/deadlock; counters/logs reconcile | Not a power/lifetime claim |

Minimum software acceptance recommendation: B01–B09 and B11–B15 on a precisely pinned qualified Renode build, at least three identical end-to-end repeats; B10 if trustworthy frame-drop control exists. B03/B04/B05 must be positive or C1-B remains PARTIAL. Hardware matrix remains DEFERRED when board is unavailable.

## 13. Risks and open decisions

| Risk/question | Evidence | Treatment |
|---|---|---|
| MAC ACK absent in verified Renode integration | WP3-A/C0 NO_ACK | PRE gate; no disabling ACK; separate authorization if model work exceeds scope |
| sendto acceptance vs later MAC failure | Core ID consumed at bounded TX queue admission; sent_to_socket is local | Verify target error timing; no Core retransmission without new protocol approval |
| Fragment RX capacity | 12-fragment estimate vs 16 default buffers, cache=1 | Measure final UIM+radio link and high-water; include ordinary RX reserve |
| Reassembly concurrency | Native default cache=1 | Initial one-inflight profile and explicit overlap failure/capacity test |
| C0 large heap/pools | Probe is not Core image | New combined build/map; do not copy values as final |
| IPv6 scope/IID | Existing loopback exact endpoint tests only | Capture real net_if addresses/index and assert static table |
| Link security absent | Zephyr feature experimental and no key provisioning | No confidentiality/authentication claim |
| Renode fidelity | Fork PR #3 open; analog CCA unsupported | Pin tree/assemblies; emulator-only; hardware for RF/energy/power |
| Physical hardware absent | A.3 hardware values deferred | Not a design blocker; real hardware gap remains deferred |
| Formal baseline | No formal requirement/Gate change authorized | Keep design proposed; no status changes |

## 14. Future hardware validation

With two nRF52840 DKs, retain pinned Zephyr image/config and run designated H tests. Record board revision/serial, firmware SHA-256, Zephyr/SDK/tool hashes, PAN/channel, MAC addresses, static IPv6 table, antenna placement/distance and environment. Use an 802.15.4 sniffer where possible to capture data PSDU, ACK, retry, fragment tag/offset and timing. UART alone cannot prove RF PSDU/ACK.

Use Zephyr ThreadAnalyzer/stack sentinel, network slab/current/max statistics and bounded pool counters. Capture before/during/after RX, TX, max frame, overlapping peer, loss/timeout and shutdown. Compute static reservation once from ELF/map; keep dynamic high-water separate and avoid double count. Whole-system runtime total remains UNKNOWN unless every allocator and stack is covered.

Use calibrated profiler for idle/RX/TX/ACK/backoff/retry workload as §9.3. No power threshold is proposed because no product requirement or hardware baseline authorizes one.

## 15. Design and implementation authorization boundary

This is architecture and acceptance design only. It does not authorize product code, Core API/ABI/Wire Format changes, UDP Adapter behavior changes, driver/RADIO model changes, firmware deployment, RF tests, C2 or C3. The companion IMPLEMENTATION-AUTHORIZATION-REQUEST.md is a draft for maintainer decision.

No formal REQ/TC/DAG/Gate/M0/M1 status changes. WP3-A and WP3-C.0 retain their recorded results; WP3-C1-A remains distinct from C1-B. This design is ready for review, not an implementation pass.
