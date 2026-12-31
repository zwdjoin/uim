## 最新持续验证与交付状态

PRE12.2.4 维持 PARTIAL / BLOCKED_EXTERNAL_DEPENDENCY。仿真候选、长测与剩余问题见 [交接](engineering/reports/product-mvp/wp3-c1-b/pre12-2-4/HANDOVER.md)。PR #141 保持 Draft / OPEN，PRE10 未启动。

---

## PRE12.2.3 当前交接

隔离 Zephyr 已实现硬件 ACK 有界重试及 MAC 接收去重。实际 L2 测试通过，正常与受控丢 ACK 各 10/10，双端竞争 4/10。整体 PARTIAL/BLOCKED，真实 RF 未验证。PRE12.3、PRE10 未启动。详见 [PRE12.2.3 报告](engineering/reports/product-mvp/wp3-c1-b/pre12-2-3/HANDOVER.md)。

---

## PRE12.2.2 隔离模型调查

ROOT_CAUSE_PARTIALLY_CONFIRMED。模型专项 48/48，独立代码审查 PASS。最终基础通信 6/7，受控丢 ACK 后未恢复，稳定性 BLOCKED。Zephyr 硬件 ACK 错误路径提前返回，限定修复需单独授权。PRE12.3 与 PRE10 未启动，真实 RF 未验证。见 [调查交接](engineering/reports/product-mvp/wp3-c1-b/pre12-2-2/HANDOVER.md)。

---

## PRE12.2.1 调查交接

大包 ACK 仿真调查部分确认。候选模型仍有重复运行失败，独立评审 BLOCKED。先检查时钟锁顺序与同周期事件，再完成反转实验及完整回归。PRE10 未启动，真实 RF 未验证。详见 [PRE12.2.1 交接](engineering/reports/product-mvp/wp3-c1-b/pre12-2-1/HANDOVER.md)。

---

## PRE12.2 修复与验证检查点

HAL 源码测试与 TEMP 专项通过，联合无线验收 PARTIAL。原始模型下 512/1080 B ACK 调度失败，真实硬件 BLOCKED_EXTERNAL_DEPENDENCY。PRE10 未启动。详情见 engineering/reports/product-mvp/wp3-c1-b/pre12-2/IMPLEMENTATION_REPORT.md 及该目录的 HANDOVER.md。

# 当前交接（2026-12-27，PRE12 联合根因定位完成）

调查基线为 GitHub main `f18458174fe6a67eb1971c1abcc0fe604eb14b92`，工作位于独立 worktree `investigation/wp3-c1-b-pre12-joint-root-cause`。PRE11 九次 trace-on Renode 运行中 ACK arm 均返回 false；Nordic HAL 源码把该结果定位到 Timer/PPI/RADIO-ready 后续判据路径。首个 FRAG1 的同步 MAC 发送返回 NO_ACK 后，Zephyr 立即退出分片发送循环，因此这些运行没有继续调用 FRAGN 构造器。该结论适用于现有插桩 Renode 证据；实体硬件及未插桩固件根因仍未确认，Renode/HAL 事件语义差异和诊断时序影响仍待判别。

PRE12 报告、证据索引和最小实验计划见 `engineering/reports/product-mvp/wp3-c1-b/pre12/`。本轮只读分析，没有修改产品/协议/无线源码，也没有重跑模拟器或硬件。PRE11 保持 PARTIAL/BLOCKED，PRE10 保持 BLOCKED。下一步先由独立 Reviewer 对报告和证据边界作只读复核；后续判别实验及任何修复须保持各自授权范围。

---

# 当前交接（2026-12-27，PRE11 诊断交付已合入）

- PR [#139](https://github.com/zwdjoin/uim/pull/139) 已 squash merge；PR head `4383ee7fe01fa90ad3aab007d2d62f300800383e`，merge commit `146ca52b8d0cc0b6c059546bcfda9061988604ae`。GitHub 已确认 PR closed/merged，main 包含该 merge commit。
- 最终 PR head CI：10 SUCCESS、1 SKIPPED（macOS Bootstrap，按 workflow 配置跳过）、0 FAIL、0 PENDING。Run IDs：Studio `51979568707`、Studio UI `51979568711`、Bootstrap structural checks `51979568652`、WP3-B Zephyr Core-only `51979568701`。
- PRE11 诊断设施和证据归档已进入 main。PRE11 产品无线验收仍 **PARTIAL/BLOCKED**：56 B Core/UDP 双向交付在 Renode 可观察，但 MAC ACK 仍 NO_ACK；512/1080 B 只观察到 FRAG1，FRAGN/重组未通过；没有实体 nRF52840 双节点 RF 证据。Trace 9/9 仅代表观测完整性，不代表通信成功。
- PRE10 继续 BLOCKED；后续先解决 ACK arm 成功链和 FRAGN 重组证据，不得将本次诊断能力合入误记为无线验收通过。
- 本次只合入测试诊断设施、证据和文档，没有修改 UIM 产品通信行为、公开 API/Wire Format、Zephyr 生产代码、Nordic HAL 源码或 Renode RADIO 模型行为。

---

# PRE11 诊断能力建设交接（原始实施与交付修订）

- 基线 `7d4e060928fa569fd92861b2fa59b488dd442e76`；独立分支 `feature/wp3-c1-b1-pre11-diagnostics`。
- 测试专用 Core/UDP、6LoWPAN fragment、Nordic HAL/RADIO hooks 和离线校验器已实现；没有改产品通信逻辑或上游生产实现。
- Python diagnostics 30/30、Host CTest 73/73、nRF52840 clean build、PRE6 ancillary 20/20、Renode IPv6 Core/UDP、RADIO 18/18 均通过。56/512/1080 B Renode 各重复 3 次；trace ON/OFF 56 B 对照完成。
- 最终固件的观测 trace 完整性 9/9，ring dropped=0。56 B Core/UDP 双向交付完成但 ACK 仍失败；512/1080 B 仅观测 FRAG1，FRAGN/重组未验证。真实双节点射频 BLOCKED。独立 Review 对 PRE11 实现提交 `81add2956c45dbd308f1b1e72d03cd4c0c974cb5` PASS。后续 head 的 CI 结果只认 PR #139 当前 Checks 页面；旧 head 的检查不冒充新 head。PRE11 阶段不标记完成，PRE10 不启动。
- 证据与限制见 [PRE11 Evidence Index](engineering/reports/product-mvp/wp3-c1-b/pre11/EVIDENCE_INDEX.md)、[Plan](engineering/reports/product-mvp/wp3-c1-b/pre11/PRE11_PLAN.md)。

---

# PRE6-FIX 专项修复

PRE6 12/12，扩展 20/20。Host 73/73、nRF52840、Renode IPv6/Ancillary 和 RADIO 18/18 通过。补丁限定 Zephyr socket ancillary，PRE10 仍 BLOCKED。见 [专项报告](engineering/reports/product-mvp/wp3-c1-b/pre6-fix/EVIDENCE_INDEX.md).

---

# 当前交接（2026-12-24，WP3-C1-B 技术方案设计）

- 当前 GitHub main 与本地 origin/main：4eb155d90988a3a5187c0b7c5ee1df8946e104eb。PR #135 已 squash merge；精确 Head 必需 checks 成功，macOS Bootstrap skipped 不计通过；merge SHA 的 Studio、Studio UI、Bootstrap structural、WP3-B Zephyr push CI 均成功。PR #135 的 GitHub reviewDecision 为空；此前独立本地评审 PASS 不是 formal GitHub Review。
- WP3-C1-A.3 软件资源测量已完成；PR #135 修正后的 RX/TX data-pool 历史峰值为 Renode 9/16 和 16/16，关闭后 live=0。真实板 RAM/Stack/network buffer 依维护者决定 DEFERRED；总运行时 RAM peak UNKNOWN。证据见 engineering/reports/product-mvp/wp3-c1-a3/RESULT.md。
- WP3-A 仍 PARTIAL：默认 MAC ACK 结果为 NO_ACK，完整 ACK 闭环和受控 CCA busy/release 未完成。UIM PR #112 OPEN，Head e3b022213e959b30ee03d5efd01e87e4f8754f34，GitHub reviewDecision 为空。
- WP3-C.0 诊断报告位于未合入实验 worktree；默认 ACK 仍失败。no-ACK/ALOHA 的 1080 B opaque UDP echo 不证明 UIM Core frame 或默认无线验收。Renode Infrastructure Fork PR #3 OPEN，Head 63fd8bfafbb1fdaba33d0b1d4086ccd246b44fc4；模型级测试不证明 Zephyr ACK 闭环。
- 本会话维护者批准仅完成 WP3-C1-B 技术设计、对账和实施授权草案。产品实现、Core/API/Wire、UDP 语义、IEEE driver、Renode model、真实射频、C2/C3 均未获批准；不得开始产品修改。设计材料见 engineering/reports/product-mvp/wp3-c1-b/。
- MAEF 锁 v0.5.2；project-sidecar host 为 NOT_CONFIGURED，当前 CLI 不可用，正式 Runner/Lease/Fencing 未验证。未声称 MAEF 原生 recover 或执行器证据。

---

# 当前交接（2026-12-24，WP3-C1-A.3 软件资源测量完成；硬件测量延期）

- 当前分支 `test/wp3-c1-a3-data-pool-peaks` 基于 `origin/main` `3a1e4a0875d02e14dd4b5b15a48d727939b97166`。改动只涉及测量补丁、测试辅助输出、报告/证据和恢复记录，不改 Core API/ABI、Wire Format 或生产 UDP 行为。
- 维护者批准因没有实体 nRF52840 开发板而延期真实板 RAM、Stack、网络 Buffer 测量；状态为 DEFERRED，不是 A.3 软件阶段的完成门槛。全系统运行时 RAM 峰值仍 UNKNOWN。真实硬件测量留在 UIM WP3 Backlog；Renode 结果只算仿真软件证据。
- 最终 Zephyr v3.7.0 测量 ELF SHA-256 `f557392109f0e7f3b985f6868b9f9db8669b4870374c4ad5051e4a525bfb96ac`，clean build Flash 216,520 B、静态 RAM 150,368 B。独立 live-entry 计数在三次最终 Robot E2E 一致：RX peak 9/16 (1,152/2,048 B)，TX 16/16 (2,048/2,048 B)，shutdown live=0、available=16/16。Host CTest 73/73。前期计数器错误尝试全部保留为诊断证据且不作为 PASS；原始日志和 SHA-256 见 `engineering/reports/product-mvp/wp3-c1-a3/evidence/`。
- 当时的 Review/CI/合并状态为历史快照；PR #135 后续已在上方记录中核验并合并。未启动 C1-B/C2/C3，未改变正式 REQ/TC/DAG/Gate/M0/M1。
- MAEF lock 0.5.2；host NOT_CONFIGURED，当前 `maef` CLI 不可用，正式 Runner/Lease/Fencing 未验证。

---

# 当前交接（2026-12-23，UIM WP1–WP3 阶段性收尾）

- 最新核验的 GitHub `main`：`77eb42fd1f88c0ff5a5151e7be53003155066261`（PR #122 文档基线同步普通 merge；PR #121 收尾 merge `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`）。PR #121 和 PR #122 的精确 Head 必需 checks，以及 PR #121/122 合并后 main 的四个 push workflow 均 SUCCESS；macOS skipped 不计通过。
- WP3-B B1–B4 已合入（#114–#117，产品预算 4/4），文档 #118/#119、项目收尾 PR #121 和基线同步 PR #122 已合入。B4 为 Renode 单节点真实 C11 Core 生命周期软件验证，不是实体板/RF/功耗验收。
- WP3-A 仍 PARTIAL：默认 MAC ACK NO_ACK；完整 ACK 闭环和受控 CCA/CSMA-CA busy 证据未完成；PR #112 OPEN，Head `e3b022213e959b30ee03d5efd01e87e4f8754f34`，未见 GitHub formal reviewDecision。
- WP3-C.0 本地分支最终 SHA `a3494c35707102fbd98d2bb2ee1a8b8f1dface44`（基于 C0 起始 main `c2839672d5c09f5c20f45e88cd443e9102504862` 的两个本地实验提交，未推送/未合并），状态 PARTIAL。默认 ACK FAIL；no-ACK/ALOHA 结果仅诊断。精确 SHA 的独立只读 review PASS，但不表示产品验收。C1–C3 未授权。
- MAEF lock 0.5.2、host NOT_CONFIGURED；本环境 `maef` CLI 不可用；Progress revision 35 未更新。不得宣称正式 recover/Runner/Lease/Fencing 已验证。
- 本次新增的细节、PR/Issue 清单、开放问题和证据入口见 `engineering/reports/project-closeout/` 五份报告。正式 REQ/TC/DAG/Gate/M0/M1 未变。
- 下一步先由维护者决定 ACK/CCA 专项授权及 C0 后续；无关 Core/Studio 任务只有在另有明确有效授权时继续。

---

# 当前交接（2026-12-23，WP3-B 最终集成完成）

- WP3-B 收尾文档 PR [#118](https://github.com/zwdjoin/uim/pull/118) 精确 Head `88bed59830faf939a3f47610304e10a458c7631d` 经独立 Review PASS、精确 Head 必需 PR CI 成功后，以普通 merge commit `ed479275e7d91ac8e18b28a85597495d56972317` 合入 main。PR merge 后的 main push CI：Studio `51346615644`、Studio UI `51346615611`、Bootstrap structural checks `51346615563`、WP3-B Zephyr Core-only `51346615698`；Bootstrap macOS skipped，不计通过。

- WP3-B 授权来自 Issue #113，期限为批准后 14 天或 4 个产品 PR 孰先。PR #114/B1 与 #115/B2 已合并，PR #116/B3 已合并；B4 为第 4 个且最后一个产品功能 PR，授权未延期。当前阶段授权没有扩大，MAEF v0.5.2 正式 Runner、Lease/Fencing 仍未验证，使用批准的有限本地执行例外。
- `origin/main` 在 B3 合并后为 `705df83753082f0bfc0a298caf98c38ec9eebb04`。B1/B2/B3 merge 分别为 `58aa0c56b88199070dc4d7ee376f196c2bc4628e`、`6e0890e25a6c8a51d670506abd2a672b6655a7b1`、`705df83753082f0bfc0a298caf98c38ec9eebb04`。B3 PR #116 精确 Head `66cfc65aad40fb5bd20432f80daa08cd38c12866` 独立 Review PASS、必需精确 Head CI PASS；其 main push 工作流 `51335757568`、`51335757618`、`51335757544`、`51335757552` 成功。macOS Bootstrap skipped，不计通过。
- B4 PR #117 已以普通 merge 集成；最终 Head `6df72e5266676088a3f37d154d12e239fdec9291`，merge SHA `2bf7e4933ca575c08d28802a787756c9ff51bc57`，Head 是 main 祖先。精确 Head 的 Zephyr、Bootstrap Ubuntu、MCU crypto、Mesh ASan/UBSan、Runtime、Worker ASan/UBSan、Studio Browser 和 product-batch PR checks 均通过；macOS skipped。独立 review PASS 见 [PR #117 review comment](https://github.com/zwdjoin/uim/pull/117#issuecomment-7993844919)。实际 C11 Core/Zephyr 固件在 Renode 1.17.1 运行，pristine 构建产物 SHA、Host 37/37、三次 Robot 成功结果及故障注入证据见 `engineering/reports/product-mvp/wp3-b/WP3-B4-ACCEPTANCE.md` 与同目录 `evidence/b4/`。Renode 结果仅是单节点软件验证，不是实体板、RF 或功耗验证。
- B4 修改写集为 `platforms/zephyr/samples/core_boot/src/main.c`、`tests/platforms/zephyr/wp3_b4_lifecycle.robot`、WP3-B.4 验收报告/日志及本交接/项目状态记录。未修改 `include/uim/**`、Core 产品源码或公共 API/ABI，未改 REQ/TC/DAG/Gate/M0/M1。
- B4 合并后产品功能 PR 预算为 4/4，WP3-B 授权到达 PR 上限并结束，不自动延期。merge SHA `2bf7e4933ca575c08d28802a787756c9ff51bc57` 的 main push 工作流全部成功：Studio `51341316008`、Studio UI `51341315959`、Bootstrap structural checks `51341315990`、WP3-B Zephyr Core-only `51341315988`。Bootstrap macOS job skipped，不计通过。正式 REQ/TC/DAG/Gate/M0/M1 状态未改变。

---

# 当前交接（2026-12-22，WP2-A Crypto Backend 已集成）

- 基线 main 为 `98192f83e74579e1d4f6772d77f70b047b572575`。WP2-A 产品 PR [#110](https://github.com/zwdjoin/uim/pull/110) 的精确 Head `7471ce5ea8c7b24f391918b875428552efe8073c` 已普通合并，merge SHA 为 `b2148d2218203324462f45c004721681e1d2a5f0`；Head 是当前 main 祖先。主线 push CI 三个 workflow 均成功：Bootstrap structural checks `51044874591`、Studio `51044874590`、Studio UI `51044874535`。PR 精确 Head 必需检查全部成功；macOS Bootstrap 为 skipped，不计通过。
- 独立只读代码评审绑定精确 Head `7471ce5ea8c7b24f391918b875428552efe8073c`，结论 PASS，无阻断或高严重度问题；评审覆盖内部 backend、ABI/wire 兼容、密钥清理、CMake 隔离、依赖与许可证。PSA 配置未启用 threading backend，候选实现依赖 Core 外部串行调用；多线程并行首次使用未验证。
- Host OpenSSL Debug、ASan/LSan、UBSan CTest 各 70/70；MCU 候选 Debug、Release（CMake 固定 revision 实际抓取）、ASan/LSan、UBSan CTest 各 35/35。Standalone Core Host 与 MCU 候选 adapter smoke 各 1/1。验证均在 Debian 13 x86_64 / GCC 14.2，不是 MCU 交叉编译或硬件验证。新增 Linux/GNU linker allocation guard 在测试期间覆盖 `malloc/calloc/realloc`，未观察到候选 PSA 初始化、签名、验签、hash 和 wipe 路径分配；此为受测 host 路径证据，不是目标设备全局堆证明。
- 依赖锁定：Monocypher 4.0.3 `ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f`、TF-PSA-Crypto 1.1.2 `6315e1554bc28fddeb1d8ef7646fc06a5da6aa8e`、framework `ced31491c5ec907a6be533512f19dc1779230ac1`。详细证据、原始 CTest 输出及 SHA-256 位于 `engineering/reports/product-mvp/wp2-a/`。
- PR/阶段计数：WP2-A 已消耗其独立授权的 1 个产品功能 PR；WP3-A 仍有单独授权，但按维护者要求必须串行，WP2 收尾后才开始。WP2-B、WP3-B、WP3-C 不在授权范围。没有变更正式 REQ/TC/DAG/Gate/M0/M1 状态。
- MAEF 锁仍为 v0.5.2；当前环境 `maef` CLI 不可用，正式 Runner、Lease/Fencing 未验证。本轮使用已批准的隔离 Worktree 本地例外，未伪造凭据。MAEF 原生 Progress revision 未更新；本交接与 Issue #105/106 进度记录供恢复，不能冒充原生 Progress 操作。
- 下一步：先完成 WP2 记录 PR 的普通集成，再按 Issue #106 已批准范围实施 WP3-A：Zephyr nRF52840 双节点 Renode IEEE 802.15.4 MAC 实验。WP3-A 是模拟实验，不代表真实硬件验证；不涉及 Core 产品代码、WP3-B/C 或其他 MCU 扩展。

---

# 当前交接（2026-12-22，PR #103 Runtime 安全关闭修复已集成）

- `origin/main` 最新核对为 PR #104 merge commit `885e9bab56fe52ea49cbc7f7c959270adbc7bec5`。PR #103 Runtime fix Head `3290052bb37f008de336dce3603d55e4592434a2` 以 merge `59cb7183ce4a0d3f8a8133522351ea2522c8fed2` 进入 main，且是 main 祖先。PR #104 恢复文档 Head `207643944f4c3b46af5360d6938195115c21ee37` 普通合并至 `885e9ba`。为保持 PR #103 独立，Runtime 修复从原来的 docs 分支 base 重放到 main 并只保留五个 Runtime 路径；原始 `c255b7c0f9f02a1dcde0973a12afa7d017f5d743` 不属于 main 祖先，不能将其 SHA 描述为已合并。
- 根因与修复：DES run-boundary callback 延长运行 horizon 后，若 heap head 已进入新 horizon，旧路径可能先推进虚拟时间，导致新启用事件迟到并使关闭时收到 DispatchError。修复在推进时间前派发该事件，另增加失败时 Runtime/Core/Host/network/DES 状态诊断；Busy 传播与 Core safety guards 未改。
- 精确 Head CI（PR event，Head `3290052`）：Studio Browser run `50931521234` 成功；Studio run `50931521265` 的 Runtime、Worker ASan、Worker UBSan 成功；Bootstrap structural checks run `50931521421` 的 Ubuntu Bootstrap、Product Batch、Mesh ASan、Mesh UBSan 成功。合并后的 main `59cb718` push CI：Studio run `50932301744`、Studio UI run `50932301969`、Bootstrap structural checks run `50932301846` 全部成功。PR #104 精确 Head `2076439` 的 Studio UI run `50933373616`、Studio run `50933373656`、Bootstrap structural checks run `50933373547` 全部通过；merge 后 main `885e9ba` push CI run `50947367691`、`50947367751`、`50947367765` 全部成功。以上 macOS jobs 均 skipped，不计通过。
- 独立针对性评审由第二评审 Agent 对 Head `3290052bb37f008de336dce3603d55e4592434a2` / base `b47e7958fdaadff25f07eb39287595e95e44f013` 给出 PASS、无阻断。其核实 base-to-head patch 与旧 Head `c255b7c` 的 Runtime patch 字节一致，`git diff --check` clean。评审覆盖 `RuntimeSessionStats`：这是仓库内静态 Simulator/Runtime C++ 类型，不属于 Core 公共 C API/ABI；未发现独立安装/导出或二进制布局稳定承诺，也未发现独立外部消费者。新增字段改变结构布局，因此不承诺对未知 out-of-tree 二进制消费者兼容；仓库内无此消费者证据。
- PR 描述中的既有回归证据报告 Runtime/Simulator CTest Debug、ASan、UBSan 各 69/69，Studio 前端 10/10 且生产构建成功；100-Core Worker 关闭重放为 100/100 关闭、10,098 帧送达、无 pending/drop；20/20 Playwright E2E 通过。本次未重复执行这些测试。PR 描述报告的原始本地日志未在仓库内找到，因此这里将这些数值标为 PR 描述所载证据，不声称本轮重新采集。
- 本次 Runtime 修复归类为 Runtime/Simulator 可靠性缺陷修复，不计任何 Studio 产品功能 PR 预算。正式 REQ、TC、DAG、Gate、M0/M1 和阶段授权均未改变。Issue #101 仍 OPEN、作为评估/规划入口；本次只核对状态，不启动其中的新产品工作。
- PR #102 的原 Head `0f921b5cc762e2a6af77476e20f936981d92ef55` 的 PR-event Studio Browser run `50842833663` 中，Vitest 10/10、前端 build、Worker build 和 Chromium 安装成功，失败发生在真实 Core E2E：`session.spec.ts:252` 等待90秒仍未完成，Worker 报 `unknown: safe stop/drain/close failed`、`stop=4 close=4`。与 PR #103 修复的 run-boundary horizon 竞态一致，不是单纯浏览器启动/依赖环境失败。PR #102 只包含恢复文档；将其文档变更保留并重放到包含 PR #103/#104 的 main 后重新验证，不重复实施 Runtime 修复。
- 当前 UIM lock 为 MAEF `0.5.2`、host `NOT_CONFIGURED`；本机 `maef` CLI 不可用。正式 Progress revision 35 与历史 `NEEDS_REVALIDATION` 未改、未伪称 recover 通过。Issue #95 已关闭归档，V0.2 产品 PR #96–#100 达到5/5并结束授权；PR #103/#104不计产品预算。Issue #101 仍只授权评估/设计/规划，当前无剩余获批产品实施预算。

## 历史检查点（2026-12-21，Studio V0.2 收尾与下一阶段规划入口）

- GitHub main 最近提交核对为 `b47e7958fdaadff25f07eb39287595e95e44f013`，对应 Studio V0.2 最后一项产品 PR #100 merge commit。接手时仍须重新核对最新 main。
- Studio V0.2 五项产品功能已交付并普通合并：PR #96（实验库容量/保留预览）、#97（归档/导出/恢复）、#98（可视化场景编辑器）、#99（真实仿真 pause/resume/time-step）、#100（证据保护的实验清理）。阶段预算 5/5，授权结束、不自动续期。V02 编号顺序与 PR 编号顺序不同；Issue #95 已补充准确映射、CI/评审边界及正式状态说明，并关闭归档。
- 最终 Head 的必要 CI 与独立评审均按各 PR 检查点记录通过；macOS checks skipped/deferred，不计通过。V02-3 旧库/归档记录默认 unknown 并保留；只有人工显式分类为 ordinary 的过期记录可逐条清理，受快照重验和事务保护。
- Studio V0.1 见 Issue #89、PR #90–#93；Core 复杂场景阶段见 PR #79/#81/#82/#85/#86，PR #84 是缺陷修复、PR #87 是收尾记录。Core-only Linux C11 构建与生命周期 smoke 已有证据，但 MCU 交叉编译、Renode 固件仿真、真实硬件验证尚未完成。
- 新阶段综合入口：Issue #101（UIM Core 嵌入式适配与 Studio 工程验证平台建设）。首轮先做 Core/正式需求差距对账、OpenSSL/密码学后端与 MCU 资源评估、Renode/工具链选型、Studio 工程验证路线及 MAEF v0.5.2 调度能力核查。Issue #101 仅作为评估/设计/规划入口，不构成产品代码、固件、硬件、合并或发布授权。
- Issue #83 MCU/Renode 保持 Deferred，待 Core 成熟度评估及独立实施授权。正式 REQ/TC/DAG/Gate/M0/M1/M5 状态不因 V0.2 产品交付自动改变。MAEF Runner/Lease/Fencing 尚未验证；Progress revision 35 历史 NEEDS_REVALIDATION 保留，不伪造正式调度凭据。
- 下一步：从 Issue #101 开始进行轻量接手与差距评估，优先复用已有证据，避免重复全量审计；Agent 数量最多 4 个，普通单功能优先单 Agent。

# 当前交接（2026-12-18，复杂场景仿真与嵌入式准备阶段收尾）

- 环境UTC时间核验为 `2026-12-18T08:46:43Z`；授权保守截止 `2027-01-01T00:00:00Z` 尚未到期。按授权记录及 GitHub 实际合并事实，五项功能 PR #79、#81、#82、#85、#86 已交付，计数5/5，阶段因数量上限结束。PR #80 为恢复文档、PR #84 为缺陷修复，不计产品功能 PR。
- GitHub `main` 通过 PR #86 普通合并到 `456bf394570e546293854e800af1472a1d16d291`；精确 Head `9620ad03cca1e1f16b69bc1709d159a8f801deec` 于 `2026-12-18T08:45:42Z` 合并。Ubuntu bootstrap、product-batch、ASan/LSan、UBSan 全部成功；macOS skipped/deferred，不记通过。分支保护详情 API 曾返回403，未声称读取全部规则；本次使用普通 GitHub merge，没有绕过。
- 用户要求的温度/湿度/气压异构 Provider/Capability 真实闭环已经由 PR #82 合并：四个真实 C11 Core 链式场景完成三类调用、能力匹配与结果汇总；100-Core并发场景有210请求/响应、200外部与10内部 completion 消费，结果、日志SHA见 `engineering/reports/product-mvp/complex-scenario/heterogeneous-environment/RESULT.md`。多跳 PR #81 与即时路由唤醒 PR #84 均已进入主线；多跳链/环/网格/显式稀疏、分区恢复、安全关闭及相关Sanitizer证据见 `engineering/reports/product-mvp/complex-scenario/sparse-multihop/FINAL-RESULT.md`，文件校验和通过。
- PR #86 功能五实现独立 C-only Core build 和真实生命周期 smoke demo；strict C11/C++17全仓 Debug、ASan/LSan、UBSan各69/69，Core-only对应各1/1。独立评审指出并促成修复失败路径quiesce与allocator alignment问题，最终复核无阻断。依赖矩阵及原始验证证据见 `engineering/reports/product-mvp/complex-scenario/embedded-platform/`。
- 本地 `main` / `origin/main` 已同步为 `456bf394570e546293854e800af1472a1d16d291`。原始 `feature/embedded-platform-prep` 工作区中的未跟踪 sparse-multihop 轨迹及 `work/` 文件保持未触碰，未加入收尾记录提交。MAEF CLI不可用；progress revision 35、历史 `NEEDS_REVALIDATION` 与 MAEF #117保留，不伪造lease/revision/fencing/Runner。正式 GATE、DAG、REQ/TC、M5任务及里程碑验收状态不变。

---

## 历史交接（2026-12-18，功能四 PR 合并前检查点；以下状态已被本节新检查点取代）

- 主线 `main` / `origin/main` 当前为 PR #84 merge commit `13f8209322a974b5628062ae863da627a82a2f99`。PR #84 最终 Head `e85cedca4dc584b46f7dcfd813750d6e3fdcd89e` 于 `2026-12-18T07:14:04Z` 普通 GitHub 合并；没有启用自动合并或绕过门禁。分支保护详情 API 返回403，未声称读取全部规则。
- 五项授权功能当前交付计数3/5，原授权生效时间、14天/5 PR孰先和截止 `2027-01-01T00:00:00Z` 不变；MAEF 0.3.25限定本地执行例外有效，不伪造正式lease/revision/fencing/Runner。
- 功能二多跳实现已交付：100个真实Core的chain、ring、grid、explicit chain远程任务成功，100/100安全关闭，正常拓扑零丢帧；100-Core断链恢复任务成功，注入故障丢帧如实计数、待处理帧为0；Grid Debug/ASan/UBSan结果一致。Debug、ASan/LSan、UBSan全仓各47/47；精确Head Actions run `50235975979` 的Ubuntu bootstrap、product-batch、ASan、UBSan成功。macOS skipped/deferred，仍不记通过。评审结论绑定PR Head并记录在PR评论 `issuecomment-7831837017`；本地证据见 `engineering/reports/product-mvp/complex-scenario/sparse-multihop/FINAL-RESULT.md`。
- 功能三 PR #82 已交付并合并：四真实 Core 链式温度/湿度/气压三类任务均成功，100-Core并发能力回归通过。PR 首轮 CI 的四个100-Core Demo等待窗口缺陷已修复；最终 Head Ubuntu CTest、product-batch、ASan、UBSan全部通过，macOS skipped/deferred。独立复核未发现阻断。报告见 `engineering/reports/product-mvp/complex-scenario/heterogeneous-environment/RESULT.md`。
- PR #84 修复 routed send 后未立即执行 Host Poll 的调度遗漏。t=220 设备89和99的双向认证租约有效，但旧路径无数据帧发出，pending route work 等到 t=300 身份公告轮次才推进；没有观察到认证拒绝帧。修复后100 Core网格89→99认证消息及时送达且零丢帧。Debug、ASan/LSan、UBSan CTest 各69/69；100 Core分区恢复任务成功，注入断链的1帧丢失如实计数。PR独立评审无阻断。macOS skipped/deferred，不计通过。
- 功能四已建立 1/2/10/100 Core Debug 基线，并做了配对优化验证。产品提交 `5244760d1224d3091fe4494bb5556c224c162496` 增加网络帧槽/字节高水位指标；`b9212eb6e659d6ec90eac2ed9223a9a41f83590e` 将固定 1,080 B 帧数组改为有界槽中的按帧长惰性分配。100 Core 全互联 VirtualNetwork 容量估值 11,961,808→2,720,324 B（-77.26%），RSS峰值 29,368,320→20,193,280 B（-31.23%），配对总阶段耗时中位变化 -0.05%；网格/链/环/显式稀疏也降低 VirtualNetwork 估值 52–58%，耗时差异在约 -6.42% 到 +1.71%。所有拓扑投递数、零丢帧及摘要不变。原始配对 JSONL、三套CTest日志和SHA256见 `engineering/reports/product-mvp/complex-scenario/resource-profiling/`。Debug、ASan/LSan、UBSan 全仓 CTest 在产品 Head `b9212eb` 各69/69通过；独立只读评审无阻断。逐 Core 管理器字节拆分及单次 Ed25519耗时当前无可用计量接口，不作声称。功能四PR尚未创建/合并，阶段功能计数仍3/5。
- 当前分支 `feature/resource-profiling` 基于 PR #84 合并主线；功能四已通过本地实现、测试和独立评审，正在整理必要证据及恢复记录，随后进入产品PR和精确Head CI。没有性能指标阈值或功耗改善承诺。
- 当前环境没有可用MAEF CLI（`maef`命令不存在，Python模块也不可导入），故 `.maef/progress.json` revision 35 保留不变，不伪称新progress record或recover通过。MAEF历史 `NEEDS_REVALIDATION` 和Issue #117保留；PR #84合并事实已由GitHub实时核对。正式GATE、DAG、REQ/TC、M5任务定义、任务状态和里程碑验收不变。授权计数、期限及macOS延期见 `engineering/recovery/product-mvp/AUTHORIZATION.json#complex_scenario_embedded_stage_authorization`。

功能三实施细节：公共C ABI仅新增环境 Capability/Operation 常量，既有结构布局和签名不变；真实Core注册环境 Provider，Host经现有认证路径执行读取。无周期采样的Host通过DES/HAL同刻唤醒服务入站工作，容量不足时有限次回退；样本队列满仍返回Capacity。并发100-Core专项为210/210 Provider响应、200个外部completion及10个内部completion消费，无丢帧。macOS仍延期验证。阶段计数3/5，下一项功能四已获原授权。

---

# 当前交接（2026-12-17，分布式自主协作阶段收尾）

- `main` / `origin/main` 已同步至 `77c433bfe6062305335e9af87172ef0823d00ff8`，包含 PR #77 的合并提交；PR #77 Head `1138eef772767ecd2acaee5ddf47b45f321244bd` 于 `2026-12-17T17:04:35Z` 普通合并。
- 分布式自主协作阶段五项产品功能全部交付，计数5/5，阶段授权结束，不自动续期。授权保守截止 `2026-12-31T00:00:00Z` 未延长。不得从该阶段授权推导新产品开发权限。
- 功能五是独立可运行 JSONL 环境监测协作 Demo，基于真实 Core/Runtime/Simulator/DES/Virtual HAL。1/2/3链、10/100星型运行成功；100 Core 两次摘要一致、8个任务成功并安全关闭。Debug/ASan+LSan/UBSan全仓CTest各59/59。完整原始结果和SHA见 `engineering/reports/product-mvp/distributed-autonomous-collaboration/collaboration-demo/RESULT.md`。100 Core星型运行不等于100节点多跳链验证；能耗是虚拟模型，任务观察时间是轮询上界。
- PR #77 精确Head workflow run `50108002682` 的 product-batch、Ubuntu Bootstrap、ASan、UBSan成功；macOS跳过且仍延期，不记通过。独立评审无阻断并记于PR。
- MAEF progress recover 历史 `NEEDS_REVALIDATION` 保留，Issue #117已存在；未声称正式恢复通过。无lease/revision/fencing/Runner证据。正式任务/DAG/REQ/TC/GATE-M0/M3/M0/M1验收未变。
---

## 历史交接（2026-12-17：分布式自主协作阶段启动）

基线 `main`/`origin/main` 为 `9bcc25c7abb5e1b37046e31cbeed6b765e32fee1`；已核对 PR #66–#72 的集成，上一阶段在 5/5 结束。当前授权覆盖五项分布式自主协作产品功能，计数 0/5；保守截止 `2026-12-31T00:00:00Z` 或五个产品 PR 孰先，不延期。维护者明确批准 MAEF 0.3.25 限定本地执行例外；不重新初始化、不伪造 MAEF 调度凭据，不改正式任务、DAG、REQ/TC、GATE-M0/M3 或验收状态。progress revision 19 原 checkpoint 指向 PR #66 合并前状态，本阶段使用 MAEF 支持的 progress record 建立新检查点后需重核恢复诊断。

PR #74 已以普通 Merge 合并，merge commit `d4207441f52681b407fe143ddda61d7e42843591`；当前 main 集成计数 2/5。功能二在真实 Core 中提供有界资源快照、allowlist 默认拒绝的认证远端查询、本地时效缓存和 UNKNOWN 超时，Simulator 虚拟能量与 Core 真实预算分开。精确 PR Head `71d17fc285b265405640feda7f4acfd76ff185e4` 的 Ubuntu Bootstrap、product-batch、ASan 与 UBSan 检查通过；macOS skipped/deferred。独立技术评审绑定该 Head 无阻断；本地 Debug、ASan/LSan、UBSan 全仓 CTest 各 54/54，原始日志与 SHA256 见 `engineering/reports/product-mvp/distributed-autonomous-collaboration/distributed-resources/`。当前 worktree `/workspace/uim-capability-auto-discovery` 在 `feature/distributed-task-management`，基于上述 merge commit，继续功能三：版本化、有界任务描述、生命周期、Operation 关联和结果收集。progress recover 对旧历史 checkpoint 仍报告 `NEEDS_REVALIDATION`，上游 MAEF #117 已有跟踪；progress check 当前记录有效。该诊断非阻塞，正式任务/门禁/验收状态不变。
## 历史交接记录（2026-12-17：低功耗网络与动态拓扑阶段完成）

当前主线 `main` / `origin/main` 为 `66ef4da08468b9259b01f1e734302cb5332e7092`。五项已授权产品功能均交付，阶段计数达到 5/5，授权结束、不自动续期。第五项 PR #71 在精确 Head `f1043193473cc98e85508deeb441131dc666e7a1` 通过 Ubuntu Bootstrap、product-batch、ASan 和 UBSan 后普通合并；merge commit 即当前 main。macOS 检查跳过，仍属延期验证 Backlog，不记为通过。

功能五在既有真实 Core/Simulator 网络上补齐 1/2/10/100 Core Ring、断链恢复后远程查询/调用和并发调用验证。Debug、ASan/LSan、UBSan 全仓 CTest 各 51/51。100 Core Ring 远程场景：201 Provider 请求/响应、200 外部 completion 消费、0 丢帧、0 待处理包、100 Core 全部关闭。双调用者并发场景：100 Core、10 个不同 Provider、8 个并发操作成功提交、2 个有界拒绝，消费完成后重试均成功；210 请求/响应、10 内部与 200 外部 completion 消费、关闭成功。原始日志、JSONL 和 SHA256 见 `engineering/reports/product-mvp/dynamic-topology/concurrent-remote-capability/`。

阶段限定原生执行例外随阶段结束。不得伪造 MAEF lease/revision/fencing；正式 GATE-M0、DAG、REQ/TC、任务状态及 M0/M1 验收不变。未获新的明确授权前，不开展下一阶段产品实现。

## 历史授权与执行背景（2026-12-17：大规模低功耗网络与动态拓扑阶段）

维护者已批准五项连续产品功能：可配置拓扑与性能基线、多跳消息传输、动态拓扑与恢复、休眠/唤醒与虚拟能耗、多设备并发远程调用及规模验证。阶段计数从 0/5 开始；14 天或五个独立产品功能 PR 孰先结束。因原始消息精确时间未暴露，保守截止不晚于 `2026-12-31T00:00:00Z`，不得延期。批准基线 main 为 `8af70e56315a038fe5eeb5ee8cb4ef82dfefec88`。

MAEF 正式 Runner/调度不可用；维护者已明确批准本阶段五项功能的限定原生执行例外。不得声称或生成 MAEF lease/revision/fencing，不改变正式任务状态、DAG、GATE-M0、REQ/TC 或 M0/M1 验收。macOS 验证保留为延期 Backlog，不记为通过；Linux、严格 C11/C++17、ASan/LSan、UBSan、ABI 兼容、精确 Head CI、必要独立评审及普通合并要求不变。

功能一 PR #66 已普通合并，Debug、ASan+LSan、UBSan 回归各 48/48，1/2/10/100 真实 Core 与六种拓扑测试证据保留在 `engineering/reports/product-mvp/dynamic-topology/configurable-topology/`。当前 main 包含 PR #68 合并提交 `ca1eb16249741653fdf6667352ef36be1ec3ab18`，阶段交付计数 3/5。

多跳功能已由 PR #67 在精确 Head `11b1aea267ab55727ea010f930ae00355a2de69b` 普通合并；实现提交 `ebf659ab073aa836b1db63edee3228c11a302aef`，合并提交 `2b340030c321c93d609fd0a0c24feb7927265d78`。PR 触发 run `50007641581` 的 Ubuntu、product-batch、ASan/LSan、UBSan 全部通过；重复 push run `50007638280` 同样通过。macOS 两个 Job 为 SKIPPED，仍属延期验证。独立安全评审通过，Debug、ASan+LSan、UBSan 全仓 CTest 各 51/51。中继篡改签名字段、伪造/错关联路由证明、响应队列满/超时重试和重复业务交付的测试已加入。原始日志在 `engineering/reports/product-mvp/dynamic-topology/multihop-device-id/`。PR 合并前 mergeStateStatus 为 CLEAN；分支保护详情 API 返回 403，未读取全部规则。多跳远程 Capability 业务闭环尚未实现，留在后续已授权切片。正式 GATE-M0、DAG、REQ/TC、任务和验收状态不变。

PR #68 已交付功能三；当前在分支 `test/multihop-security-regressions` 为已合并多跳能力补充定向回归，随后继续功能四休眠/唤醒与虚拟能耗。新增 `SimulationRuntimeSession::set_device_network_online` 只切换预配置 Core 的网络成员状态，Core/Host 本身继续运行；离线时该端点不收发；每次成员状态变化递增端点代次，每次链路 up/down 递增有向链路代次；排期帧捕获这三种代次，快速离/重入或断/复链都丢弃旧包。重新上线后通过现有签名身份发现与多跳路由恢复。现有 `set_link` 也继续支持运行期链路变化；Session 进入停止阶段后拒绝拓扑写操作。Debug、ASan+LSan、UBSan 全仓 CTest 各 51/51；测试原始日志在 `engineering/reports/product-mvp/dynamic-topology/dynamic-membership/`。这是局部功能验证，不代表正式需求验收。PR #68 已在精确 Head `b62a29ac24c7de2b43d0a107824d0f8755739753` 普通合并，merge commit `ca1eb16249741653fdf6667352ef36be1ec3ab18`；Ubuntu bootstrap/product-batch/ASan/UBSan 均成功，macOS 为 SKIPPED/延期。独立评审通过。新增端点和有向链路 generation fencing 的实现提交为 `ee3ea9379717517830d6342ebe93695b193d8b73`；阶段计数现为 3/5。对 PR #67 多跳实现的补充安全审查未发现生产代码阻断，仅建议增加旧会话 route proof 与 Ring 重复发现负测；测试提交 `23f531a31b623023a5bbcaa04f305b3d6ec080b9` 已补齐，含活动 discovery/pending 前置断言。Debug、ASan+LSan、UBSan 全仓 CTest 各 51/51，独立复核通过。测试专用 follow-up PR #69 已创建：https://github.com/zwdjoin/uim/pull/69；初始实现提交 `23f531a31b623023a5bbcaa04f305b3d6ec080b9`，证据检查点提交 `bf99d46cdc904d0e9d640ce2c4cb958646c90726`。现更新授权恢复记录后需以最终 PR Head 等待 CI；不计为新产品功能。macOS 仍延期不记为通过。

## 历史交接记录（2026-12-17：多设备网络互联阶段收尾）

多设备网络阶段四项产品切片全部交付并合并，阶段计数 4/4，授权结束，不自动延期。PR #64 最终 Head `b1f0106583eae77dbb19b3d18603abdf239153d8` 通过 Ubuntu bootstrap、product-batch、ASan、UBSan 后普通合并，merge commit `66b6337345a6857b28e7e7eeba8f529e02a8d212`；本地 `main` 已快进到该提交。分支保护详情 API 返回 403，未读取全部规则；未使用管理员、force、自动合并或绕过。

交付的 `network_scale_demo [1|2|10|100]` 使用真实 C11 Core、Runtime Host、DES、Virtual HAL、VirtualNetwork、Identity 和 Remote Capability。100 Core 全部创建并关闭，远程查询/只读调用成功；Provider 请求/响应 201/201、completion 消费 200、DES 事件 10,104、送达帧 9,904、丢帧/待处理包均为 0；Core allocator peak sum 10,699,232 B，进程 peak RSS 28,651,520 B，墙钟约 20.7 s。四次运行 digest 一致。Debug、strict C11/C++17、ASan+LSan、UBSan 全仓 CTest 各 46/46。独立评审 PASS。原始日志、结构化结果和 SHA256 位于 `engineering/reports/product-mvp/network-stage/network-scale/`。

macOS 检查在 PR #64 最终 Head 为 skipped/deferred，不算通过，列入 Backlog。PR #62 先前取消发生在 Runner 分配前且无测试步骤，判定为基础设施故障；其旧 Head targeted rerun 后通过，最终 Head macOS 仍未执行。正式 GATE-M0、DAG、REQ/TC、任务状态、M0/M1 验收结论保持不变。后续产品工作需要新的明确授权。
---

## 历史交接记录（2026-12-16：CAP-001 限定产品实施）

当前 `main` / `origin/main` 为 `67efb143de7148ec5ff8041fef17d675731220ab`；CORE-008 PR #57 已普通合并，阶段计数 4/5。当前分支 `feature/cap001-capability-instances`，基础为该 main；CAP-001 仍是本阶段最后一个已单独授权的产品切片。MAEF 正式任务调度不可用时，按维护者明确批准的限定实施例外执行；不伪造 lease/revision/fencing，不改任务 YAML、DAG、REQ/TC、GATE-M0 或 M0/M1 结论。

维护者另批准最小生命周期修正：Core STOPPED 后允许只读查询及满足完整安全条件的 Provider unregister 清理；STOPPED 后仍禁止 register、replace 和生产重启。注销遇到 Capability/Source/queued Trigger/Operation/completion/request/cancel/UNKNOWN/未确认静默/Host endpoint 在途引用时必须 BUSY 且不改变状态。候选正文已修正，当前文件 SHA256 `88096ab10f21c4af5037d0956e72a8a11cbf1e18be99852454435a6902833fde`；PR #53 最终合并契约原始 SHA 和批准基线保留在授权 JSON。Host route 代码未改动。

CAP-001 实现按原十条路径进行；STOPPED unregister 兼容修正只涉及获批的 `core/runtime/core_runtime.c` 和 `tests/core/test_provider_registry.c`。实现提交 `c27dd33f7aabc00d5b2e79e81f6a6e58bf05f841` 已通过独立评审；PR #58 已创建并保持 OPEN，最新 Head 需实时核对。MAEF progress revision 16 VALID。该精确实现提交的本地 Debug、ASan+LSan、UBSan 全仓 CTest 各 31/31；已有真实 1/2/10/100 Core scale 测试重复运行、各实例完成并关闭，数据仍属局部产品验证而非正式验收。日志 SHA 在 AUTHORIZATION.json 中。评审发现的 Provider-local drain 缺口已修为 Runtime-wide Operation/completion drain；精确 Head GitHub CI 尚在运行。

PR #58 在最终 Head `965c6e1ea7d84826af630778cdbb2d8a1063b944` 普通合并，merge `c6d64406a62e1d30b6cbc716b37e3453d955acaa`（2026-12-16 14:49:34 UTC），本地 main worktree 已 fast-forward 到该提交。PR-triggered CI run `49823357014` 的所有 required workflow jobs 全绿；独立评审 PASS。交付计数达到 5/5，本阶段立即结束；原 14 天期限未延长，任何新工作需新的明确授权。MAEF #117 恢复问题继续在上游处理；progress recover 仍保留 NEEDS_REVALIDATION，不增加 UIM workaround。下方内容为历史状态，仅供追溯。

## 2026-12-12 产品恢复：私有安全句柄与有界事件队列

PR33迁移已集成（a2d25cf），CORE003已由PR34合入main（072174f）。CORE004产品源e5dfa76已通过PR35普通合并进入main，合并提交eae23cb；PR35精确Head独立评审、PR CI和主线CI均成功。Debug/ASan+LeakSanitizer/UBSan各8/8；FIFO、payload副本、共享预算、序号耗尽和停止后排空条件见 engineering/reports/product-mvp/m1-stage/core-004/RESULT.md，保留真实失败及修复记录。只实现私有原语，不含Runtime/HAL接线。

M1阶段原期限2026-12-16T16:00:00Z或六产品PR孰先，当前交付3/6；PR32两项L-B范围已执行。CORE-005 Timer Manager依赖CORE-004与GATE-M0；CORE-006异步Operation依赖CORE-003、CORE-004与GATE-M0。二者任务仍为CREATED/proposed/BLOCKED_PENDING_DEFINITION，005无requirement/test refs，006仅有候选MVP-REQ-005/TC-CAND-005引用；当前缺少获批的具体契约、接口/精确文件范围和可执行测试定义。PR32批准不覆盖005/006，需维护者分别批准各切片具体实施契约与代码路径，且不能移除GATE-M0依赖。正式REQ/TC/YAML/DAG/Gate/验收状态不变，Runner未验证；自动加载UNKNOWN（新宿主只读FS初始化失败）、独立显式读取成功，CLI/项目锁0.3.25，MAEF111原生桥接限制保留。MAEF progress账本revision 7绑定产品源e5dfa76，并单独记载主线合并事实；原始测试证据未改。后续以实时GitHub与本节链接为准，下方旧快照保留历史。

## 2026-12-12 产品恢复：CORE-003 安全句柄

MAEF迁移PR33已合并进入main a2d25cf；CORE003已按PR32限定五路径实现，产品源fa10bf68，PR34待最终评审/CI/普通集成。Debug/ASan/UBSan各7/7，独立复跑通过；实际命令与宿主恢复失败/成功边界见 engineering/reports/product-mvp/m1-stage/core-003/RESULT.md。自动加载仍UNKNOWN（全新宿主只读FS初始化失败）；独立显式读取成功、CLI0.3.25，正式Runner未验证，MAEF111旧引用桥接限制保留。

当前批次只交付私有句柄原语，不含Runtime/HAL接线；下一步完成PR34评审/CI/集成，再CORE004私有队列。PR32两独立L-B已批，M1截止2026-12-16T16:00:00Z或六产品PR，当前PR34计2/6；正式任务/REQ/TC/Gate和未验收状态保持，不伪造lease/fencing。后续GitHub事实以实时PR为准，下方旧快照为历史。

## 2026-12-12 MAEF 迁移与恢复检查点

本轮仅授权 MAEF 框架迁移、兼容调整、测试、提交和创建 PR；禁止合并迁移 PR、产品研发、需求范围变更、删除历史。迁移报告和实际命令证据见 `engineering/reports/maef-migration-20261212/README.md`。迁移基线 UIM `ad464d1be500d92afe95cc4b1bbbf2075ff5d3d5`；后续 GitHub 状态以实时 PR 为准。

恢复时先读取本节，以下日期较早的摘要保留作历史，不可当作当前状态：CORE-001/002 已在主线；PR31 已合并（merge `835d89e52097f89652c1e0182c53e277a49f33a4`）；PR32 批准 CORE-003/004 的两个独立限定 L-B 实施范围，仅有契约记录、尚无对应产品实现。批准原文见 `specifications/candidates/core-freeze/CORE-003-004-HANDLES-QUEUE-APPROVAL-CANDIDATE.md`（以实际文件名和 PR32 核对）。M1 阶段 L-A 例外保守截止仍为 2026-12-16T16:00:00Z 或六个产品 PR 孰先，现计1/6；旧 S4 阶段授权已到期。下一产品任务为 CORE-003 私有安全句柄，随后 CORE-004 私有有界队列；执行前核对 PR32 专门批准、五路径、依赖和阶段期限。本迁移不执行这些产品任务。

15份原规范缺失/未冻结、80项正式 REQ proposed、候选 TC NOT_RUN、正式任务 CREATED/proposed/BLOCKED_PENDING_DEFINITION、M0/M1 未验收及 MAEF adapter/Runner unverified 均不变。局部批准例外不改正式门禁，也不产生 lease/revision/fencing 或 ACCEPTED。开放旧 PR1/6 保留。项目 AGENTS、Codex 配置与既有历史记录受保护。

# M1 阶段当前交接（2026-12-03）

最新核对基线为 `origin/main = 99b9583be7cfa30ab98e46e0fcd980cee85ead95`（PR #30 已合并）。本批在隔离 worktree `/workspace/uim-core-002`、分支 `feature/core-002-bounded-pools` 实现获批的私有有界对象池与 CORE-001 测试补强；初始产品实现提交 `55e2f13e0e80bc8ba234da6dd7eb172f97762dc7`；根据 macOS CI 的 `<uchar.h>` 缺失修复了 C11 对齐类型识别，修复提交 `7301cb79cab13694f65b873195d1dc371d5a8dac`。随后 push run `47128769897` 证明同一 PR Head `ea3da975be6ad023d755e9ba02d300493bcd24d7` 的 `tests/core/test_memory.c` 仍因 `<uchar.h>` 失败（修复遗漏），已在获批测试路径提交 `3606f766efcedd12541384e2ea832a73a1081870` 删除该依赖并使用等价 C11 对齐类型。修复后根 Debug/ASan/UBSan 各6/6通过；最新提交的 GitHub CI 必须重跑。原产品层及 S1–S4 实验的复跑日志与 SHA 见 `engineering/reports/product-mvp/m1-stage/core-002/`。PR [#31](https://github.com/zwdjoin/uim/pull/31) 已创建并保持 OPEN（非 Draft、目标 main、未合并）；当前 PR Head 与 CI 必须实时核对，不能算已合并产品能力。准确批次批准、八个路径和候选摘要见 `engineering/recovery/product-mvp/AUTHORIZATION.json#core_002_batch`；批准候选 Git blob `6b88412c6aea99ea166ce2a55b4bb01ce2fbba22`，文件 SHA-256 `f462a239842badcd8b87685417ffa2180940cc4c2b44b9dc73a29d849796966f`。

M1阶段保守截止仍为 `2026-12-16T16:00:00Z`，六个实际产品 PR 或到期孰先复评；CORE-002 的产品 PR #31 已提交评审、OPEN且未合并，计数1/6。PR最新Head/CI必须实时查验。CORE-001批次已随PR #29结束；CORE-002具体L-B已批准，公共C ABI不变。完整GATE-M0、M0/M1、L-C、正式REQ/TC/任务状态保持不变。

当前 Linux x86_64 / GCC 14.2 / CMake 4.5.1 验证绑定产品源提交 `55e2f13e0e80bc8ba234da6dd7eb172f97762dc7`：严格 Debug、ASan+LeakSanitizer、UBSan 的 `core_memory`、`core_lifecycle`、C/C++ ABI 共4项均通过；根构建完整6项通过。S1–S4 实验回归：S1 15/15、S2 1/1、S3 2/2、S4 19/19，均仍是实验而非产品验收。详细命令、原始日志和 SHA 在 `engineering/reports/product-mvp/m1-stage/core-002/`。

旧工作树 `/workspace/uim-m1-stage`、`/workspace/uim-core-001` 与 `/workspace/uim-spec-prep` 保留，未覆盖或清理。接手先核对远端 main、PR、所有 worktree、未推送修改、阶段撤销/期限/计数和本批八路径。初始化无真实动态资源，C2/C5/C6-init-failure 仍为 N/A。没有后台调度器，不声称会话结束后继续执行。以下历史交接保留原文。

# 历史交接摘要（PR #30 合并及 CORE-002 批准前）

- 最新核对：`origin/main` 为 PR #28 squash 合并提交 `6fa9d64656ce97b7cfad69a477811c36147d7abc`。PR #28 已合并；CORE-001 产品分支 `feature/core-001-device-lifecycle` 位于独立 worktree `/workspace/uim-core-001`，实现提交 `369a5180c2ff0d90c8af1394e3e6601c678abeb2`，产品 PR [#29](https://github.com/zwdjoin/uim/pull/29) 已创建、非 Draft、等待评审；合并前以该 PR 最新 Head/Checks 为准。
- CORE-001 单批授权来源、有效期、九文件写集和不变的正式状态见 `engineering/recovery/product-mvp/AUTHORIZATION.json#core_001_batch`。正式任务 YAML 仍 CREATED/proposed/BLOCKED；完整 M0/M1、L-C 和门禁未改变。MAEF Runner 未验证，按已批准 L-A 例外执行，不生成 MAEF 凭据。
- 本地 Linux x86_64、GCC/G++ 14.2.0、CMake 4.5.1：strict、ASan+LeakSanitizer、UBSan 三套完整 CTest 各 5/5；C2 init 资源失败和 C5 FAILED 清理/重建明确 N/A（本片无真实 init 资源和可达失败源）。日志路径与 SHA、可复现命令和独立评审见 PR #29 描述；原始日志在 `/tmp/uim-core-001/20261203T081147Z-strict-83197`、`081148Z-address-83197`、`081149Z-undefined-83197`。
- PR #1 和 PR #6 的历史分支与成果保留；本轮未重新检查其实时评审/CI 状态，接手时以对应 GitHub PR 页面为准，不清理或覆盖其工作。
- 当前知识：REQ046–050 属于分布式任务协作；REQ055 是身份主体绑定；Provider Registry、Runtime Host、Virtual Discovery 和 Simulator 的研发顺序按 `engineering/tasks/M1/` 的显式依赖读取。S1–S4 都是实验成果，不等于正式 Core/Provider/Simulator 验收。
- CORE-001 全局任务 YAML 仍是 CREATED / proposed / BLOCKED_PENDING_DEFINITION；正式全局 `allowed_write_paths` 仍为 `core/runtime/**`。本地授权例外只覆盖登记的九文件和一个 CORE-001 批次，不修改 CR-M0-002/006 其他任务范围。
- M0/M1、A01–A11、G0–G11 和 `strict` exit 2 保持原状态；CORE-001 单批通过不代表完整正式验收。MAEF Runner/宿主实际加载版本仍未验证，不伪造 revision、lease 或 fencing。

以下为历史状态交接，时间戳和结论只代表记录时点；最新状态以当前Git和以上摘要为准。

---

# ChatGPT → Codex 正式交接（候选）

## 当前主线检查点（2026-12-02）

UIM 远程 main 为 `1f8970807d5c360904b317e2a553bc3bb5b312aa`。PR #18–#22 已按依赖顺序合入：设备休眠、分布式路由发现、网络休眠协调、100节点低功耗矩阵及两中继顺序休眠/唤醒。PR #20–#22 的最终基线 CI（产品批次、Ubuntu、macOS、ASan、UBSan）通过；独立复核无集成阻断。PR #22 增补节点2/75唤醒后路径恢复断言。

所有现有 worktree 在本轮检查时均干净，分支和历史证据保留。PR #1、#6 仍 OPEN，因冲突、freeze-readiness 失败及缺少独立评审而保留，不作为已批准任务；M0/M1 和正式 S4 状态不变。低功耗算法仍处于 C++ Mesh 仿真实验范围，不是 Core/HAL 设备自治实现，也没有证明一般节能或全网寿命改善。

下一步是按已授权顺序进行 MAEF 最新主线的只读接入兼容性检查。详细状态见 `PROJECT_STATUS.md`、`engineering/recovery/product-mvp/RESUME.md`。


## 最新集成检查点（2026-12-02）

PR #18–#21 已合入 main；PR #21 merge SHA `63929fe4993530b5dee926ed8d239435eceab114`。PR #22 目标已改为 main。现有 worktree `/workspace/uim-sleep-rotation`、分支 `feature/s4-100node-sleep-rotation` 干净起始并已合入最新 `origin/main`；当前自动合并只在 `PROJECT_STATUS.md` 产生冲突，已保留 PR #22 顺序休眠状态与主线最新基线信息。代码和相关日志已自动合入。独立复核确认主线休眠竞态逻辑与顺序轮休测试保留，并补充节点2/75唤醒后的路径恢复断言；候选尚未提交/推送/构建，当前环境无 CMake。PR #22 旧头 `c335b13` 的绿色检查不能替代新基线验证。

下一步：提交并推送 PR #22 原分支，等待产品批次、macOS、ASan、UBSan 等新 CI；通过后按用户授权合入。PR #1/#6 保留开放；正式 S4/M0/M1 未验收；MAEF 阶段尚未开始。


## 最新集成检查点（2026-12-02）

PR #18、#19、#20 已合入 main；PR #20 merge SHA 为 `f4947bb9d3d1bdaf69a74902830d986e8b2dec52`。PR #21 已基于 main，当前提交 `df6d556119f8ae20618c4b1048f0ae9b97761c95` 已推送至原分支。首次主线整合 CI 报告 `-Werror=misleading-indentation`，已修复并推送；随后产品批次、Ubuntu、macOS、ASan、UBSan 全部通过。独立复核无合并阻断，另补全重放比较对自主路由 hop 数和休眠统计的覆盖。

PR #21 的 5 种拓扑/20 组策略矩阵和 100/250/500 消息数据已保留。PR #22 仍依赖 #21，头 `c335b131`，尚未对齐新基线。PR #1/#6 保留开放。正式 S4/M0/M1 未验收。当前可按用户授权合入 #21；之后再更新并验证 #22。MAEF 阶段尚未开始。

## 2026-12-02 最新检查点：500 条负载及 PR 状态

活动矩阵分支 `/workspace/uim-low-power-matrix`，`feature/s4-low-power-experiment-matrix`，本轮结果提交 `2484621`。Release 500条消息矩阵位于 `engineering/reports/product-mvp/s4-low-power-matrix/long_run_500.json`，20组内部重放一致，整份 CLI 输出独立运行两次字节一致，SHA-256 `f36635541695c63f9b254a8d9aa71c1b19ac57f98ea330eb7092ea3fd1db1a36`；全组 `drop_capacity=0`。环、网格、随机及弦环多数对照中两路由结果相同，不能宣称节能；未测网络整体失效/分区统计。摘要已补入同目录 `RESULT.md` 和 `PROJECT_STATUS.md`。

GitHub 最新状态：PR #18 (`233d56e`) Ubuntu/macOS/product-batch/ASan/UBSan 通过；PR #19 (`e64451f`) 全检查通过；PR #21 (`2484621`) 的 Ubuntu/macOS、产品批次、ASan、UBSan 均通过；PR #22 (`e5124a6`) 同类检查也均通过，且已同步包含 PR #21 新基线。PR #18 (`233d56e`) 与 #19 (`e64451f`) 的相关检查通过；所有 PR 均 OPEN、未见评审结论。分支保护 API 返回权限不足，故未合并。

下一步应继续产品工作：调查路由策略为何在多拓扑下无差异，补充具有相同初始路由状态的公平路径选择实验；再设计可测量网络分区和存活比例的长时场景。不得将当前固定500消息窗口称为整体网络寿命或完整长期验收。正式 S4、M0/M1 状态不变。

目标仓库 git@github.com:zwdjoin/uim.git，目标分支 main。此包未推送。

## 2026-12-02 后续：100节点中继轮换休眠

当前工作树 `/workspace/uim-sleep-rotation`，分支 `feature/s4-100node-sleep-rotation`，基于 PR #21 头。新增100节点冗余环测试：节点2、75先后协调休眠和唤醒；节点2休眠时1→51经节点100投递，节点75休眠期间74→1仍成功，活动路由均绕开75，唤醒后重发现及后续投递成功。双跑确定性一致；Debug、ASan（泄漏检测开启）、UBSan 各1/1通过。独立复核确认无预置路由或全局拓扑判断；详细日志见 `engineering/reports/product-mvp/s4-low-power-matrix/relay-rotation/`。

测试和结果记录已提交并推送为 [PR #22](https://github.com/zwdjoin/uim/pull/22)，base 为 PR #21 的功能分支。PR #22 的 Ubuntu/macOS、产品批次、ASan、UBSan 检查全绿，尚无评审；PR #21 CI 全绿，仍 open。PR #18–#20 未合并；读取 main 分支保护接口返回403，没有合并 main。

## 2026-12-02 当前交接：100 节点低功耗矩阵

当前工作树 `/workspace/uim-low-power-matrix`，分支 `feature/s4-low-power-experiment-matrix`。此分支基于休眠协调 PR #20，并包含 A/C 路由寿命比较实验。低功耗矩阵已推送为 [PR #21](https://github.com/zwdjoin/uim/pull/21)，以 PR #20 分支为基线；本轮 500 条实验提交 CI 已全部通过，尚无评审。PR #16、#17 已合入；PR #18、#19、#20 仍 open、未见评审且已有 CI 通过。账号不能读取 main 分支保护规则，不合并 main，也不将已绿 CI 当作评审或合并授权。

新增实验程序 `experiments/mvp-s4/low_power_matrix.cpp` 和 CTest `s4_low_power_matrix`。固定 100 节点、5 种拓扑、2 种路由策略、休眠开/关，共20场景；每组重复运行并比较完整 JSON。能耗按路由准备、休眠协调、负载阶段分别记账，负载数据按 TX/RX/采样/空闲/休眠拆分；节点负载前能量非零、能耗阶段闭合和无休眠计数为零均由断言检查。离线注入选择仍有电且不休眠的已学习路由中继，不把能源耗尽当离线故障。

CLI 默认100条消息，另支持 `--messages N`。额外以 Release 跑了250条负载的20组延长实验，输出在 `engineering/reports/product-mvp/s4-low-power-matrix/long_run_250.json`。环形网络中能量感知路由比最短路径多投递33条，首节点耗尽观测由47,220 ns延后到62,720 ns；总能耗增加（1,068,700 对824,600 μJ），不称为节能。

主要结果：环形网络中最短路径无休眠91/100、能量感知100/100；两者固定负载能耗分别686,000/752,500 μJ，能量策略未节省总能耗。休眠协调保护链形关键中继，并允许环形节点2单次休眠后唤醒。完整矩阵、指标口径和限制见 `engineering/reports/product-mvp/s4-low-power-matrix/RESULT.md` 及同目录 JSON。此结果是约50.7 μs固定负载实验，不是完整长期寿命或网络分区验收；尚未覆盖多节点轮换休眠和睡眠期间可靠性。

最终 Linux/GCC 验证：默认100条矩阵及4项 CLI 非法参数检查，Debug、ASan（泄漏检测开启）、UBSan 各5/5通过；三种构建的20条结果逐字一致。分布式路由 Debug 2/2、ASan/UBSan 各1/1通过。另以 Release 运行250条消息延长矩阵，20个场景逐组双跑重放一致；完整结果在 `engineering/reports/product-mvp/s4-low-power-matrix/long_run_250.json`。矩阵 CTest 上限为300秒。独立复核确认计量与容量指标口径；`git diff --check` 清洁。

恢复步骤：先查当前 worktree/status 和本交接；矩阵结果位于 `engineering/reports/product-mvp/s4-low-power-matrix/low_power_matrix.json`，GitHub review 和 CI 见 PR #21。不要覆盖 `/workspace/uim-network-sleep`（PR #20）或 `/workspace/uim-energy-experiment`（PR #19）上的其他成果。正式 S4/M0/M1 状态不变。

## 2026-12-02 当前交接：自主路由实验

当前 worktree：`/workspace/uim-energy-experiment`；分支 `feature/s4-energy-aware-routing`。PR #16、#17 已合入；PR #18 当前头提交的 Ubuntu、产品批次、ASan、UBSan、macOS 检查均绿，但仍 open、无评审且 GitHub 标为合并状态不稳定。当前账号不能读取分支保护要求，未合并 PR #18。自主路由 PR #19 的 Linux/macOS 检查均通过，合并状态 clean，仍 open 且未评审/未合并。

在 C++ Mesh 实验层实现按需 RREQ/RREP 路径向量发现、本地逐节点路由表、序列号/期限/跳数限制/重复抑制/双路径候选/切换滞回、失败后的自动发现和 50 ns 无路由请求退避；新增最短、能量、链路质量及组合策略。100 节点链形 Demo 无预置完整路径，发现到 99 跳并成功投递，重放一致；新增测试验证 10×10 网格的 18 跳路由和 100 节点环的 99 跳备选路径及故障恢复。低能量中继对照投递：最短 11/100、能量策略 100/100；能量策略总能耗更高（782,400 对 123,850 μJ），每次成功消息能耗更低（7,824 对 11,259 μJ）。匹配高能量场景两策略投递与能耗一致，显示基线路由正常。精确结果见 `engineering/reports/product-mvp/s4-100network/RESULT.md` 与 `run7/`。

本轮 Linux/GCC：S3 Debug/ASan/UBSan 各 2/2；S4 各 9/9。ASan 泄漏检测开启。新增边界覆盖退避到期、零值拒绝、时间溢出及组合策略能耗项。发现和路由表目前在 C++ Mesh 每个模拟节点上，不在 C11 Device Core/HAL 内；首个失败业务包不会自动重试。尚未实现网络级休眠协调，也未完成 100 节点环/网格/随机拓扑长期实验。正式 S4/M0/M1 状态不变。

下一步：跟进 PR #19 针对性评审；继续评估不改冻结 ABI 的 Core/HAL 本地协议承载方式，再完成随机拓扑长时与网络级休眠协调实验。已授权范围内无需重复申请普通开发任务。

## 2026-12-01 当前交接

### 当前 Git 与已交付功能

当前本地工作树：`/workspace/uim-energy-experiment`；分支：`feature/s4-energy-experiment`；基线：PR #15 合入后的 `main`（`7e121940ea6638999e59b11eb6285adf1f6e71f9`）。PR #9–#15 已在 GitHub 合并。单设备 CLI、双设备通信、10 节点 Mesh、100 节点共网/99 跳通信/节点恢复均已进入主线。能耗 PR #16 与 S1 CLI 日常 CI PR #17 已分别创建并等待 GitHub Actions 检查；PR #1、#6 是较早的 M0 工程 PR，仍开放但不包含当前产品实现。

### 本轮能耗实验

已在 S3/S4 实验层增加每个 Device Core 对应的能源账本；发送、接收、温度采样和转发事件按配置扣费；空闲和休眠用虚拟时间积分。默认能耗参数仅为仿真配置，不是硬件测量值。电量不足会拒绝该动作、保留未扣余额并增加 `drop_energy`/拒绝计数；设备不会因此自动进入休眠或离网。C Core ABI、冻结 Schema、strict 与正式验收状态没有修改。

100 节点 Demo 本轮实测：99 跳消息投递和节点离线恢复保持成功；发送 447、接收 886、转发 244；能源合计初始 100,000,000 μJ、剩余 99,909,925 μJ，其中发送 44,700 μJ、接收 44,300 μJ、采样 75 μJ、空闲 1,000 μJ、低电量拒绝 0。节点 1 剩余 999,165 μJ。重放比较包含全部 100 个节点的账本。

验证记录：S1 CLI Debug 15/15；S2 Debug 1/1；S3 Debug/ASan/UBSan 各 2/2；S4 能耗 Debug/ASan/UBSan 各 3/3。测试均为本机 Linux/GCC/CMake 运行。详细结果及后续检查点在 `engineering/reports/product-mvp/s4-100network/RESULT.md` 和 `engineering/recovery/product-mvp/RESUME.md`。

本分支已提交并推送，PR #16 已创建；当前等待 GitHub Actions 检查。MAEF 原生 Skill 已在当前会话加载使用。此次授权限于基础能耗实验，不代表能耗正式验收、完整 S4 或 M0/M1 通过。独立复审已完成；下一步查看 GitHub Actions 结果并跟进 PR 审核；PR #17 独立承载 S1 CLI 日常 CI 覆盖，没有与能耗产品代码混合。没有用户需要决定的事项。

---

以下为 2026-11-29 的历史交接；其中“产品研发未开始”“没有获批产品任务”等描述只反映当时时点，已被上方当前状态替代。

## 2026-11-29 当前交接：MAEF 文件协作与进度试用

上方“当前真实状态”保留其原记录时点，不覆盖为本轮审计事实。本轮从 UIM `main` 基线 `9266ea2805f37d75dccfd68f1e870183aa98f356` 创建独立分支 `integration/maef-native-progress-20261129`。MAEF 最新远端主线实测为 `e08744d7d82b7ac58d60ac36cff3db7cae13dd60`，已包含项目级进度账本 CLI、结构校验和只读 `recover`；版本 `0.1.0`，要求 Python `>=3.11`。

本轮实际变更和命令证据在 `engineering/reports/MAEF_NATIVE_PROGRESS_TRIAL/README.md`、`verification.json` 及同目录原始输出；项目级 MAEF Skill 副本位于 `.agents/skills/maef-native-development/`，7 个文件摘要与该 MAEF 提交一致。`.maef/progress.json` 只记录本次用户明确授权的接入变更，revision 2；`tasks` 与 `tests` 都为空，未把 `UIM-ENG-BOOT-005` 伪装成获批任务。恢复结果正确报告无活动任务/测试、`ready_to_resume=false`、阻塞和下一步。MAEF 账本不替代 UIM 正式任务状态、审批、租约或验收。

首个集成提交：`095a3d5e41ac9c50fafc814bdd950bf4676ddf75`。该提交后的独立 `recover` 已在报告中留证，退出码 1 来自账本明确的未解决阻塞，Git 工作区为空且账本摘要前后相同。

账本 revision 2 及其关联首个集成提交的元数据提交：`97a831a237065c31940e12684c38e8821ccd29ae`。它只更新 `.maef/progress.json`，不包含任务状态或测试结果。

Codex CLI 0.166.0 已发现 Skill 接口元数据，但模型请求连续超时，宿主是否实际加载/遵循仍 **NOT_VERIFIED**。系统默认 Python 3.9.6 不满足 MAEF `>=3.11`；本次 CLI 只安装在 `/private/tmp` 隔离环境，未配置 UIM 可移植运行时。项目 sidecar 部署只检查 plan，因 MAEF 缺少通用项目引用复核更新机制而未 apply；未创建 `.maef/framework.lock.json`、未改 UIM 正式 `engineering/framework.lock.yaml`。`engineering/maef_adapter.yaml` 仍 `unverified`。

没有获批可执行的既有 UIM 任务：现有 M0 任务仍为候选/阻塞状态。没有执行业务任务，也没有修改 M0/M1 状态、SPEC、业务代码或验收结论。下一步由维护者指定/批准一项现有 M0 任务及有效路径；之后才按原任务ID记录需求、依赖、路径、真实测试、证据和实现提交。project-sidecar 还须等待受控引用更新机制。接手后先核对 Git，再读取本节、试用报告和 `.maef/progress.json`，运行只读 `maef progress check` / `recover`；不得因本地账本恢复而认领任务。

## 历史真实状态（当时快照，已由后续产品交付更新）
原Bootstrap已存在；本包保留原工程任务、候选契约、测试向量及CI。没有新增UIM业务实现。完整原文0/15，正式冻结0/15；产品测试、MAEF及Codex本机能力尚未验证。历史原文片段独立保存，不能作为完整规范。

## 历史 M0 执行顺序（保留记录，不是当前产品任务）
1. 检查 FILE_MANIFEST.sha256 和本次迁移报告；阅读原文索引及阻塞清单。
2. 从原始对话导出或人工复制15份完整规范（包括版本和全部章节），保存独立历史版本，记录来源。使用 tools/bootstrap/stage_original.py 暂存并计算摘要；维护者核对完整性后通过正式变更审批导入规范路径，更新 source_manifest.yaml（FULL_ORIGINAL、批准、摘要），绝不自动批准。
3. 对照原文逐条核对需求、AC、INV、TC、任务及契约，补齐 source_traceability.csv 的条款定位和独立可执行测试。关闭冲突清单；任何缺失均阻塞对应冻结。
4. 实际验证 MAEF/Codex 版本及执行权限、租约、Worktree、恢复、证据接口。缺失通用功能回到MAEF，不在UIM重建。
5. 编译候选ABI、完善Schema、参考协议、状态机及黄金向量。维护者审批冻结，再启用正式任务调度。
6. M1–M5逐阶段验收；不得跳过M0或将参考向量通过视为产品通过。

## 历史接管提示词（保留原文，不是当前产品任务）
读取 CONTEXT.md、HANDOVER.md、AGENTS.md、START_CODEX.md、engineering/CONTEXT_OPEN_ISSUES.md 和真实Git状态。从最早可安全执行的M0任务开始，保留缺失标记；仅依实际代码及证据判定完成，不补造原文，不扩大业务，不绕过门禁。每阶段保存检查点，普通任务完成后由已验证的协调器继续调度。

## 2026-12-01 能量路由实验恢复点

当前开发工作树 `/workspace/uim-energy-experiment`，分支 `feature/s4-energy-aware-routing`。PR #16 能耗和 PR #17 CI 已合入 main；PR #18 睡眠/唤醒仍 open，macOS workflow 曾取消，最近一次重跑结果需从 GitHub Actions 确认。仓库分支保护 API 返回无权限，不能据此判断 required checks；合并前必须取得实际检查要求，当前未合并 PR #18。

路由实验实现位于 `experiments/mvp-s4/energy_router.{hpp,cpp}`，Mesh 本地广告与逐跳路径发送增量位于 `experiments/mvp-s3/mesh.{hpp,cpp}`。Demo/测试为 `energy_routing_demo.cpp`、`energy_routing_100_demo.cpp` 和 `tests/test_energy_routing.cpp`。本轮 Linux Debug/ASan/UBSan：S3 各2/2，S4 各6/6；S1 CLI Debug 15/15 和 S2 Debug 1/1 的既有验证未受此分支影响。重放及数值见 `engineering/reports/product-mvp/s4-100network/RESULT.md` 与 `run4/`。

重要限制：广告和完整路径由实验夹具预配，尚无自主分布式路由发现或中继节点按本地状态逐跳重选；100节点对照为固定环拓扑、每策略100条消息的短期实验，不是长时间多拓扑寿命研究。能量方案总能耗较高，因为成功交付的消息更多；每投递能耗在本场景约低11%。网络级休眠协调未实现，PR #18 仅承载设备休眠/唤醒基础实现且未合入。未修改冻结 ABI/Schema/strict；正式 S4/M0/M1 未验收。

下一步：确认 PR #18 macOS 重跑和保护规则；将路由实验保存到远端功能分支。随后实现自动分布式路由发现及网络休眠协调，再扩展链/环/网格/随机种子长期对照实验。

## 2026-12-02 当前交接：休眠协调与路由寿命实验

自主分布式 Mesh 路由发现已在 PR #19（`feature/s4-energy-aware-routing`）实现并验证；PR #19 CI 通过但仍待评审。PR #18 基础睡眠/唤醒的 CI 通过，但仍 open、未评审；当前账号无法读取仓库分支保护配置，也没有合并。

当前工作树为 `/workspace/uim-network-sleep`，分支 `feature/s4-network-sleep-coordination`，基于 PR #19 的路由实现并带入 PR #18 的设备睡眠/唤醒代码。协调逻辑已提交并推送，PR #20 已建立，GitHub CI 已全部通过，当前等待正式评审；没有合并。Mesh 节点依据本地路由和邻居状态投票；四节点环允许备用路径存在时休眠，链中继因无备用路由被否决；100节点环测试中，节点2休眠后1到51的消息实际改走100号首跳备用路由送达。加入过期请求代次、离线取消、提交批次容量预检和错过唤醒时间后的故障恢复。测试覆盖环路通信、链路保护、定时唤醒、重放一致、排队/准备/提交期间离线、休眠中离线并恢复通信。独立审查未发现剩余阻断。

本轮最新 Linux/GCC 14.2 验证：S3 Debug 2/2；S4 Debug 11/11、ASan（泄漏检测开启）11/11、UBSan 11/11。证据说明及边界见 `engineering/reports/product-mvp/s4-network-sleep/RESULT.md`。这仍是四节点 Mesh 仿真实验，尚不能代表100节点休眠验证或 C11 Core/HAL 内的网络自治。

100节点 A/C 路由寿命实验在独立工作树 `/workspace/uim-routing-lifetime-experiment`、分支 `feature/s4-routing-lifetime-experiment`，本地提交 `8b5e137`，尚未推送/建 PR。固定环形场景、相同初始条件与消息率下，最短策略首节点耗尽48,503 ns，能量策略65,502 ns（约长35%）；每成功消息能耗7,836与7,754 μJ，能量策略总耗能更多，因为投递消息也更多。该分支的报告在 `engineering/reports/product-mvp/s4-100network/run8/RESULT.md`；独立复核未发现初始条件、负载、控制开销或计算方面的阻断；正在按建议补充发现完成时逐节点能量对照和等量投递比较，以避免过度解读约1%的单位消息能耗差异。它只比较无休眠 A/C，不代表四策略或多拓扑对照。

下一步：按独立复核结果完成网络休眠代码集成；单独复核 A/C 寿命实验后，整合为可审核交付。随后继续100节点网络级休眠及相同负载的 B/D 对照，扩展到网格和固定随机种子拓扑。正式 S4/M0/M1 验收未通过、未变更。
# 当前交接（2026-12-24，WP3-C1-A Shutdown/Join 修复本地验证）

- WP3-C1-A 基线为 PR #125 merge `00cba6513dac36968347c9e3bfbb7a8731bb5bb3`。维护者已单独批准 Shutdown/Join 修复；产品改动仍在原 worktree，尚未提交/推送。Issue #124 的 14 天或 2 个产品 PR 额度未扩展；#125 已合并，#126 是剩余产品 PR。
- 确认的根因是示例 UDP RX 线程 3072 B 栈不足：诊断构建中 `zsock_sendto()` 前剩余 1928 B，之后仅 844 B，故障快照为 UsageFault reason 35，当前线程是 UDP RX worker，栈回溯损坏。4096 B 虽完成该次 Peer RX/Owner Join，但只余 104 B，不采用。样例现设 6144 B。Semaphore give 移至释放 Owner gate 后用于避免高优先级 Owner 被立即唤醒时与调用方持锁交错；它不是原始故障的主因。
- 本地验证：Zephyr 3.7.0/SDK 0.17.4/GCC 12.2.0 nRF52840 clean build/link 成功；Host CTest 72/72；最终固件 Renode Robot 100/100。每轮覆盖 1 次普通 Owner generation、3 次 Transport Dispatch generation、1 次双向 UDP/Core 消息闭环。最终 ELF SHA `fe3b62d1486002c425e911e51dcba082560bb99bf67891b4f876ea8ea2cc2352`；Flash 205116 B，静态 RAM 104544 B；最终栈高水位和运行时峰值 RAM UNKNOWN。
- 独立本地源代码 Review PASS，针对基线及当时源差异；不是 GitHub formal Review。尚无 #126，故 PR 精确 Head CI 未运行，不能报告 COMPLETE。详细证据见 `engineering/reports/product-mvp/wp3-c1-a/UDP-SHUTDOWN-JOIN.md`。正式 REQ/TC/DAG/Gate/M0/M1 未改变；未改 Core API/ABI、wire format、无线驱动或 Renode 模型。
# 当前交接（2026-12-24，WP3-C1-A UDP/Shutdown 修复已集成，剩余边界测试待授权）

- PR [#126](https://github.com/zwdjoin/uim/pull/126) Head `d3b175f331452a814ca6647a470be7d871040a54` 已普通合并，merge SHA `5d60bf87f715bb4942876913bc40a4e9687d134e`，为当前 main。PR 精确 Head 所有必需 CI 均 PASS；macOS Bootstrap SKIPPED。merge SHA 的 main push workflow 全部成功：Bootstrap `51517437207`（macOS skipped）、Studio UI `51517437217`、Zephyr Core-only `51517437238`、Studio `51517437295`。
- PR #126 独立技术评审 PASS，绑定精确 Head，记录于 [PR 评审评论](https://github.com/zwdjoin/uim/pull/126#issuecomment-8021803141)。该结果是独立源 Review，不是 GitHub 正式账户 Review；PR 已满足当前门禁并普通合并。
- 根因是示例 UDP RX worker 3072 B 栈不足，在 `zsock_sendto()` 后只剩 844 B 并出现 Zephyr UsageFault；4096 B 留余量 104 B，采用 6144 B。Owner cleanup-before-completion / Join 语义保持。UDP Adapter 现通过真实 Core 消息完成 loopback request/reply。
- 本地验证：Host CTest 72/72；Zephyr 3.7.0 / SDK 0.17.4 / GCC 12.2.0 nRF52840 clean build/link；Renode Robot 100/100。每轮含 1 个非 Dispatch Owner 生命周期、3 个 Dispatch Owner 生命周期及 1 次双向 UDP/Core 交换。ELF SHA `fe3b62d1486002c425e911e51dcba082560bb99bf67891b4f876ea8ea2cc2352`；Flash 205116 B，静态 RAM 104544 B；运行时峰值 RAM 和最终栈高水位 UNKNOWN。
- WP3-C1-A 保持 PARTIAL：已覆盖重复生命周期、Dispatch、队列满、真实双向 UDP/Core 消息、关闭及 Join；但没有独立注入验证 UDP 发送失败时的关闭，也没有受控地制造 socket close 与活跃 RX callback 的竞态。WP3-C1-A 产品 PR 额度 2/2（#125、#126）已用完。完成上述边界测试需维护者批准新的测试/产品 PR 预算；不启动 C1-B/C2/C3。正式 REQ/TC/DAG/Gate/M0/M1 未变。
- 详细结果见 `engineering/reports/product-mvp/wp3-c1-a/UDP-SHUTDOWN-JOIN.md`。该报告本次增量补入 merge/main CI 和剩余验证边界。

## WP3-C1-A.1 UDP 故障注入补充验收（2026-12-24）

基于当前 main `21680e70fe8c43efff1f285bb1944f427aac45e6` 的独立 worktree `fix/wp3-c1-a1-udp-failure-lifecycle` 完成 Issue #128 限定的本地补充测试。UDP `sendto` 确定性失败 + Runtime Stop/Join/Close 30/30、RX 活跃屏障 + Close/Join 30/30、Join timeout 资源保留并重试关闭 30/30 均 PASS；generation 隔离和真实 Core/UDP loopback PASS。Host CTest 72/72、Zephyr 产品和测试配置 clean build/link 均 PASS。Renode Robot 原始输出、构建记录和 SHA 清单见 [WP3-C1-A.1 验收报告](engineering/reports/product-mvp/wp3-c1-a/UDP-FAILURE-LIFECYCLE-ACCEPTANCE.md)。

Owner stack 8192/4368 B，UDP RX stack 6144/3968 B；其他可见 Zephyr 线程逐项记录但地址未命名，未猜测其网络角色。Core pool 峰值 7488/16384 B、退出 live 0 B；queue 峰值 RX 4/4、TX 1/4。总运行时 RAM 峰值、net buffer 历史峰值标 UNKNOWN。生产行为没有改动（test hook 宏默认关闭）。

待完成：对最终 PR Head 的独立 Review、必需精确 Head CI 和普通集成。WP3-C1-A 保持 PARTIAL；不将本地 E2E 当作 GitHub 门禁或最终产品验收。正式 REQ/TC/DAG/Gate/M0/M1 未改。


## 2026-12-24 WP3-C1-A.2 IPv6 UDP adapter handoff (Issue #130)

Working branch `feature/wp3-c1-a2-ipv6-peer-endpoint`, based on current main/PR #129 merge `7f3eb937449cc0e3ad0996038eb0031d8c0a2168`, in `/workspace/uim-wp3-c1-a2`. The change adds an optional Zephyr IPv6 UDP adapter with static opaque-locator-to-endpoint mapping, exact frame source locator/address/port checks, link-local scope validation, and Core payload support through 1024 B (1080 B complete frame). IPv4-only configurations remain buildable and keep the previous 64 B Core message cap. Core public API/ABI and Wire Format are unchanged.

Validation on the exact implementation: Host Debug CTest 73/73; nRF52840 IPv6 product and test-hook clean builds; IPv4-only nRF52840 clean build; final Renode Robot PASS. E2E used real Zephyr and UIM Core instances over IPv6 loopback: 56 B, 512 B and three 1080 B frames, five peer Core replies and five local `DeliverAt` successes; an incorrect source endpoint was rejected. Existing IPv4 E2E and Issue #128 lifecycle injection (30 repeats per lifecycle case) passed. F1 RX-thread mapping is now based on the named `uim_udp_rx` thread and matched exactly once. Runtime total RAM peak and network-thread high-water remain UNKNOWN; this is not physical nRF52840, wireless, or 6LoWPAN verification.

Independent read-only review passed on exact Head `70d4a1261483c499103ad712ee77b9d23840346b`; the reviewer rechecked the committed tree and manifest. PR [#131](https://github.com/zwdjoin/uim/pull/131) was squash-merged after all required PR checks passed. Merge SHA and main HEAD at integration: `2f634fd9faf82f7d928aa0a088ea8cdc325e95bc`. The required PR checks included Zephyr Core-only, MCU crypto, Ubuntu bootstrap, Studio runtime/browser, worker and mesh ASan/UBSan, and product-batch; macOS bootstrap was skipped and is not counted as passed. Mainline push checks for the merge commit are being tracked separately from the PR checks. Issue #130 remains the only implementation scope; no C1-B/C2/C3 work and no formal REQ/TC/DAG/Gate/M0/M1 state change. Details, commands, artifacts and hashes: `engineering/reports/product-mvp/wp3-c1-a2/RESULT.md` and `evidence/`.

## 2026-12-24 WP3-C1-A.3 resource measurement (Issue #128 follow-on)

Worktree `/workspace/uim-wp3-c1-a2`, branch `test/wp3-c1-a3-resource-measurement`, based on main/PR #132 merge `170b2cdadb6e29762e44ab1e334080e9767797a6`. This change adds test-only resource reporting and repeatable build reports; Core API/ABI, Wire Format, and production UDP behavior are unchanged. Product image: Flash 208,212 B, static RAM 138,720 B. Final measurement image: Flash 216,196 B, static RAM 150,368 B. Static RAM includes statically linked stacks, pools, and buffers; those must not be added a second time. Both are below the 209,715 B budget. Product configuration has 123,424 B link-time RAM unused, 70,995 B more than the 52,429 B required reserve.

The final measurement ELF (`be67acd3ef62d9987c7fcd3faf9f370f677b924e031e46aca5edc9c8aaa571cc`) passed three consecutive Renode v1.17.1 IPv4/IPv6/lifecycle and two-peer 1080-byte loopback runs. Each included five real Core frame exchanges and five Core deliveries; Robot asserted exact thread-role match status. Renode stack high-water: owner 5,368/8,192 B; UDP RX 4,032/6,144 B; network RX `rx_q[0]` 352/1,536 B; test-only peer responders 6,328/8,192 B each; ISR 216/2,048 B. RX/TX packet slab peaks were 256/128 B with zero current allocation after shutdown. Data-pool minimum-available samples were RX 12/16 and TX 7/16; these are sampled lower bounds, not exact historical peaks. Whole-system runtime RAM high-water and physical-board values remain UNKNOWN; Renode is not hardware evidence.

Host CTest passed 73/73; clean product and measurement-image nRF52840 builds passed. Full commands, output, `.config`, map, Robot XML/UART logs, tool versions, and checksums are in `engineering/reports/product-mvp/wp3-c1-a3/`. Independent review and required PR CI passed at PR #133 Head `9748eeea5b34131e695f7d5c8ab71c099722fd33`; PR #133 merged at `ff003a55c6cad63b400026477e550a54f02ec3b4`. Merge-commit main Push CI passed. macOS bootstrap was skipped. WP3-C1-A.3 remains PARTIAL for runtime/physical measurement UNKNOWNs; no C1-B/C2/C3 or formal REQ/TC/DAG/Gate/M0/M1 changes.

## 2026-12-24 WP3-C1-A.3 integration update

PR [#133](https://github.com/zwdjoin/uim/pull/133) merged normally at `ff003a55c6cad63b400026477e550a54f02ec3b4`, current main. PR Head `9748eeea5b34131e695f7d5c8ab71c099722fd33` had independent review PASS and all required PR checks PASS. Merge-commit main Push checks Bootstrap Ubuntu, Studio, Studio Browser and Zephyr Core-only all PASS. Bootstrap macOS was SKIPPED, not passed. WP3-C1-A.3 remains PARTIAL because total runtime RAM, exact net data-pool high-water and physical-board measurements remain UNKNOWN. Evidence is in `engineering/reports/product-mvp/wp3-c1-a3/`.

## WP3-C1-B PRE12.1 无线 ACK 根因追踪（调查分支，未合并）

PRE12.1 的整体状态为 ROOT_CAUSE_PARTIALLY_CONFIRMED：基线 ACK arm false 可重复；Renode Timer 缺 SHORTS/TASKS_SHUTDOWN 且 CC 计时建模与硬件共享 counter 不同，但 Timer-only 干预仍失败。完整 2×2×2 矩阵显示 baseline Timer 四种组合均失败；Timer stand-in + START+delay 两次恢复 ACK 生命周期。支持模型/HAL 调度交互，但 Timer stand-in 下 START-only、delay-only 均失败，二者组合正向；独立 Review PASS（报告 HEAD `5c3b225ba6117bae7835118d246a4b16d125e9f8`）；真实硬件仍未验证，因果状态部分确认。Renode TIMER/HAL/Nordic spec 对照、原始日志和 SHA 位于 `engineering/reports/product-mvp/wp3-c1-b/pre12-1/`。真实 nRF52840 根因 UNKNOWN（无双节点 RF 证据），PRE10 仍 BLOCKED。无产品通信修复、无合并/推送，正式验收状态未变。

## 2026-12-29 PRE12.2.6 MAC 实验

状态 PARTIAL / BLOCKED。隔离实验修正 CCA 请求拒绝分类，验证有界恢复，并定位重组缓存和 RX 描述符不足的级联影响。双节点 6/8、7/8、8/8 各 180/180 通过。多节点混合负载仍有缺失，6/8 无 pacing 为 0/30 全交付，8/8 为 29/30，6/8 加 pacing 为 27/30。候选未启用生产默认。真实双板 RF 和功耗为 BLOCKED_EXTERNAL_DEPENDENCY，产品时延和公平性目标待确认。PR #141 保持 Draft / OPEN，未合并，PRE10 未启动。详见 engineering/reports/product-mvp/wp3-c1-b/pre12-2-6/。
