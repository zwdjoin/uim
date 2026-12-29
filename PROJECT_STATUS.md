## 最新持续验证与交付状态

PRE12.2.4 维持 PARTIAL / BLOCKED_EXTERNAL_DEPENDENCY。仿真候选、长测与剩余问题见 [交接](engineering/reports/product-mvp/wp3-c1-b/pre12-2-4/HANDOVER.md)。PR #141 保持 Draft / OPEN，PRE10 未启动。

---

## PRE12.2.3 当前状态

隔离 Zephyr 已实现硬件 ACK 有界重试及 MAC 接收去重。实际 L2 测试通过，正常与受控丢 ACK 各 10/10，双端竞争 4/10。整体 PARTIAL/BLOCKED，真实 RF 未验证。PRE12.3、PRE10 未启动。详见 [PRE12.2.3 报告](engineering/reports/product-mvp/wp3-c1-b/pre12-2-3/HANDOVER.md)。

---

## PRE12.2.2 隔离模型调查

ROOT_CAUSE_PARTIALLY_CONFIRMED。模型专项 48/48，独立代码审查 PASS。最终基础通信 6/7，受控丢 ACK 后未恢复，稳定性 BLOCKED。Zephyr 硬件 ACK 错误路径提前返回，限定修复需单独授权。PRE12.3 与 PRE10 未启动，真实 RF 未验证。见 [调查交接](engineering/reports/product-mvp/wp3-c1-b/pre12-2-2/HANDOVER.md)。

---

## PRE12.2.1 状态

ROOT_CAUSE_PARTIALLY_CONFIRMED。隔离候选与单项测试已完成，正常固件通信尚未稳定，独立技术评审 BLOCKED。原 PRE12.2 状态保留，PRE10 未启动。详见 [调查报告](engineering/reports/product-mvp/wp3-c1-b/pre12-2-1/ROOT_CAUSE_REPORT.md)。

---

## PRE12.2 当前状态

HAL 源码测试与 TEMP 专项通过，联合无线验收 PARTIAL。原始模型下 512/1080 B ACK 调度失败，真实硬件 BLOCKED_EXTERNAL_DEPENDENCY。PRE10 未启动。详情见 engineering/reports/product-mvp/wp3-c1-b/pre12-2/IMPLEMENTATION_REPORT.md 及该目录的 HANDOVER.md。

# 当前状态（2026-12-27，PRE12 联合根因定位）

PRE12 只读调查绑定 main `f18458174fe6a67eb1971c1abcc0fe604eb14b92`。现有 PRE11 插桩 Renode 证据显示 Nordic HAL ACK arm 返回 false，且首个 FRAG1 的同步 MAC 发送因 NO_ACK 返回错误，Zephyr 因此不会进入下一轮 FRAGN 构造。该结论不证明未插桩固件或真实 nRF52840 的根因；PPI/TIMER/RADIO 事件差异及 trace 时序影响仍未区分。报告与实验计划见 `engineering/reports/product-mvp/wp3-c1-b/pre12/`。

本轮未修改产品源码、无线行为或验收标准，未执行新构建/模拟/无线测试。PRE11 继续 PARTIAL/BLOCKED；PRE10 继续 BLOCKED。独立交付复核完成前，不将报告标为 Review PASS。

---

# 当前状态（2026-12-27，PRE11 诊断交付已合入）

PR [#139](https://github.com/zwdjoin/uim/pull/139) 已 squash merge，merge commit `146ca52b8d0cc0b6c059546bcfda9061988604ae`。PR head `4383ee7fe01fa90ad3aab007d2d62f300800383e` 的 CI 为 10 SUCCESS、1 SKIPPED（macOS Bootstrap，配置性跳过）、0 FAIL、0 PENDING。

PRE11 诊断设施和证据归档已进入 main。产品无线验收仍为 **PARTIAL/BLOCKED**：ACK 成功链未建立，512/1080 B 未观察到 FRAGN/完整重组，真实 nRF52840 RF 未验证。9/9 trace 完整性只证明观测记录完整，不代表无线交付成功。PRE10 保持 BLOCKED。

本次未修改产品通信行为、Core/API/Wire Format、Zephyr 生产源码、Nordic HAL 源码或 Renode RADIO 模型行为。详见 [PRE11 Evidence Index](engineering/reports/product-mvp/wp3-c1-b/pre11/EVIDENCE_INDEX.md)。

---

# PRE11 状态（本轮）

PRE11 诊断基础设施已实现并完成 Renode/本地回归，但无线成功路径仍 BLOCKED，不能标记 PRE11 完成。56 B 双向 Core/UDP delivery 成功与 MAC ACK NO_ACK 同时发生；512/1080 B 接收端只看到 FRAG1，无 FRAGN/reassembly completion。最终固件九次运行 trace integrity 9/9 是记录完整性，不代表链路成功。真实 RF 没有硬件证据。独立 Review 对实现提交 `81add2956c45dbd308f1b1e72d03cd4c0c974cb5` PASS；PR [#139](https://github.com/zwdjoin/uim/pull/139) 的交付修订正在验收；pre-revision head `b7aebef04c875b01834b439d6bb88ee0fe8b5ddd` 的 20 PASS / 2 SKIPPED 是历史 CI，不代表修订后的最终 head。以 PR 当前 checks 为准。

报告入口：[PRE11](engineering/reports/product-mvp/wp3-c1-b/pre11/PRE11_PLAN.md)。

---

# PRE6-FIX 专项修复

PRE6 12/12，扩展 20/20。Host 73/73、nRF52840、Renode IPv6/Ancillary 和 RADIO 18/18 通过。补丁限定 Zephyr socket ancillary，PRE10 仍 BLOCKED。见 [专项报告](engineering/reports/product-mvp/wp3-c1-b/pre6-fix/EVIDENCE_INDEX.md).

---

# 当前状态（2026-12-24，WP3-C1-B 技术设计中；未授权产品实施）

- 当前 main/origin/main 为 4eb155d90988a3a5187c0b7c5ee1df8946e104eb。PR #135 已合并；required PR Head checks 与 merge-commit main push workflows 均成功，macOS Bootstrap skipped 不计通过。PR #135 的 GitHub reviewDecision 为空；本地独立 review PASS 不等于 formal GitHub Review。
- WP3-C1-A.3 软件资源测量已完成：精确 Renode RX/TX fixed-pool peaks 为 9/16 与 16/16 entries，shutdown live=0。真实 nRF52840 RAM/Stack/network buffer 由维护者批准 DEFERRED；whole-system runtime RAM peak UNKNOWN。详见 engineering/reports/product-mvp/wp3-c1-a3/RESULT.md。
- WP3-A 仍 PARTIAL（default MAC ACK NO_ACK；受控 CCA busy/release 和完整 ACK 闭环未证明）。PR #112 仍 OPEN；Renode Infrastructure fork PR #3 仍 OPEN。C0 no-ACK/ALOHA opaque UDP 结果只作诊断，不能证明默认 ACK 或 UIM Core frame 无线验收。
- 当前会话授权仅为 WP3-C1-B 设计、技术调研、Backlog 和实施授权申请。本阶段没有产品实施授权；未改 Core、Wire Format、UDP 产品行为、IEEE driver、Renode model 或正式 REQ/TC/DAG/Gate/M0/M1。
- MAEF lock 0.5.2；host NOT_CONFIGURED，CLI 不可用；正式 Runner/Lease/Fencing 未验证。
- 方案、B01–B15 矩阵、风险和待批准授权草案见 engineering/reports/product-mvp/wp3-c1-b/。

---

# 当前状态（2026-12-24，WP3-C1-A.3 软件资源测量完成；真实硬件延期）

- A.3 软件资源测量阶段 COMPLETE：维护者批准不等待实体 nRF52840 板。真实板 RAM、Stack、网络 Buffer 统一 DEFERRED，并保留在 UIM WP3 Backlog；总运行时 RAM 峰值 UNKNOWN。Renode 数值只代表模拟器观测。
- 精确 RX/TX fixed data-pool live-entry 峰值三次一致：RX 9/16 (1,152/2,048 B)，TX 16/16 (2,048/2,048 B)；关闭后两池 live=0、available=16/16。最终测量 ELF SHA-256 `f557392109f0e7f3b985f6868b9f9db8669b4870374c4ad5051e4a525bfb96ac`；clean Zephyr build Flash 216,520 B、静态 RAM 150,368 B；Host CTest 73/73。
- Review 发现并修正计数器曾将 `atomic_dec()` 放在可编译掉的 `__ASSERT_NO_MSG` 中；修正后独立启动分配/释放探针回到 live=0，最终 Robot 3/3 PASS。早期失败诊断仍保留但不作为最终证据。命令、日志和哈希见 `engineering/reports/product-mvp/wp3-c1-a3/evidence/`。
- 当时 PR #135 的 Review/CI/集成状态为历史快照；后续结果见上方当前状态及 A.3 RESULT.md。没有改变正式 REQ/TC/DAG/Gate/M0/M1 状态。

---

# 当前状态（2026-12-23，UIM 阶段性全面收尾）

- 最新核验 GitHub main：`77eb42fd1f88c0ff5a5151e7be53003155066261`，由 PR #122 文档同步普通合并；阶段收尾 PR #121 merge 为 `2876466e8f0f9f8f8541e6d19f759a33c8e34e1b`。#121/#122 精确 Head 必需 checks 和合并后 main push CI 均 SUCCESS；macOS skipped 不计通过。
- WP1 是只读技术评估基线；WP2-A 已交付；WP3-B B1–B4 已合入并完成 Renode 单节点软件验收；WP3-A 和 WP3-C.0 均保持 PARTIAL。
- WP3-A/C 的主要缺口为默认 IEEE 802.15.4 ACK NO_ACK；CCA/CSMA-CA 受控 busy/release 验证不完整。WP3-C.0 no-ACK 诊断成功不等于默认验收。C1–C3 未授权。
- WP3-B 产品授权 PR 预算 4/4 用尽；不自动续期。Issue #120 仅授权 C0，期限 7 天自 2026-12-23 14:35:05Z 起算；C0 PARTIAL 需维护者决定后续。
- MAEF 0.5.2 锁定，host NOT_CONFIGURED；当前 CLI 不可用，Progress revision 35 保留，正式 Runner/Lease/Fencing 未验证。
- 本轮未改产品代码或正式 REQ/TC/DAG/Gate/M0/M1。完整基线、未解决问题、交付矩阵与证据索引见 `engineering/reports/project-closeout/`。

---

# 当前项目状态（2026-12-23，WP3-B 最终集成完成）

- WP3-B 收尾文档 PR [#118](https://github.com/zwdjoin/uim/pull/118) 精确 Head `88bed59830faf939a3f47610304e10a458c7631d` 独立 Review PASS、必需 PR CI 成功，已普通合并，merge SHA `ed479275e7d91ac8e18b28a85597495d56972317`。合并后 main push CI：Studio `51346615644`、Studio UI `51346615611`、Bootstrap structural checks `51346615563`、WP3-B Zephyr Core-only `51346615698`；macOS Bootstrap skipped，不计通过。

- 当前研发阶段：维护者已在 Issue #113 批准 WP3-B.1–B.4，14 天或 4 个产品 PR 孰先。B1/B2/B3/B4（PR #114/#115/#116/#117）均已普通合并，产品功能预算 4/4，授权因 PR 上限到达而结束。正式 MAEF Runner/Lease/Fencing 未验证，实施使用已批准的有限本地例外。
- B3 当前 main merge SHA：`705df83753082f0bfc0a298caf98c38ec9eebb04`。其 merge-main CI runs `51335757568`、`51335757618`、`51335757544`、`51335757552` 均成功；macOS Bootstrap skipped。
- WP3-B.4 本地实际验证：Zephyr v3.7.0 / SDK 0.17.4 / GCC 12.2.0 clean build；真实 C11 Core 固件在 Renode v1.17.1 运行，3 次 Robot repeat 各执行 3 个 Runtime generation。内存耗尽、Runtime close BUSY 后恢复、Provider timeout/late callback 和完整资源释放均有固件断言。Host CTest 37/37；RAM 31,424 B，Flash 136,832 B。完整 SHA 与日志见 `engineering/reports/product-mvp/wp3-b/WP3-B4-ACCEPTANCE.md`。
- B4 写集仅为 Zephyr sample、对应 Robot fixture、WP3-B 报告/证据及恢复记录；没有修改 Core public API/ABI、Core 实现、正式 REQ/TC/DAG/Gate 或 M0/M1 状态。Renode 结果不是实际硬件验收。
- B4 精确 Head `6df72e5266676088a3f37d154d12e239fdec9291` 独立 Review PASS，PR checks 全部必需项通过（macOS skipped），以 merge `2bf7e4933ca575c08d28802a787756c9ff51bc57` 进入 main。该 merge SHA 的 main push CI 全部成功：Studio `51341316008`、Studio UI `51341315959`、Bootstrap structural checks `51341315990`、WP3-B Zephyr Core-only `51341315988`；macOS skipped。WP3-B 四个产品切片均已交付；Renode 不代表实体硬件、RF 或功耗验证。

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

## 当前检查点（2026-12-22，Runtime 安全关闭修复已合并）

- PR #103 Runtime fix Head `3290052bb37f008de336dce3603d55e4592434a2` 普通合并至 main，merge SHA `59cb7183ce4a0d3f8a8133522351ea2522c8fed2`；该 head 是 main 祖先。PR #104 恢复记录 Head `207643944f4c3b46af5360d6938195115c21ee37` 普通合并至 main，merge SHA `885e9bab56fe52ea49cbc7f7c959270adbc7bec5`。原 c255b7c SHA 不是 main 祖先。
- PR #103 与 PR #104 的精确 Head 必需 CI 及各次合并后 main push CI 全部成功；各 macOS 检查为 skipped，不计通过。Run IDs 见 HANDOVER 顶部。
- 独立针对性评审绑定精确 Head `3290052`，结论 PASS、无阻断。`RuntimeSessionStats` 属仓库内静态 Simulator/Runtime C++ 接口，不是 Core 公共 API/ABI；仓库中未发现安装/导出、稳定二进制 ABI 承诺或独立编译外部消费者。布局变化仅给未知的 out-of-tree 二进制消费者带来理论兼容边界。
- 原 PR #103 描述记录 Debug/ASan/UBSan CTest 各 69/69、Studio 前端 10/10、生产构建成功、20/20 Playwright E2E 通过及 100-Core 关闭重放成功。本次依照要求未重跑 20 次 E2E；PR 描述提及的原始本地日志未在仓库找到，数值按 PR 描述来源记录。
- Runtime 修复不计 Studio 产品 PR 预算；本次不改变正式 REQ/TC/DAG/Gate、M0/M1 状态或任何阶段授权。
- Issue #101 经只读核查仍 OPEN，继续作为 Core 嵌入式适配与 Studio 工程验证的评估/规划入口；本次没有启动新的产品实施。
- PR #102 原 Head `0f921b5` 的 Studio Browser PR 检查失败于真实 Worker/Core E2E 的 safe-stop/drain/close（90秒等待，stop/close code 4）；前序单测、build 和安装步骤通过。失败与 #103 Runtime 根因相符。其文档仍有 V0.2 阶段收尾信息，未因失败删除或关闭；已把当前 main 纳入文档分支准备复跑。
- MAEF 0.5.2 project lock 的 host 仍为 `NOT_CONFIGURED`，环境无 `maef` CLI；Progress revision 35 和旧 `NEEDS_REVALIDATION` 保持未改。V0.2 PR #96–#100 已5/5并结束阶段授权；#103/#104不计产品 PR。Issue #101 仅为评估/规划授权，当前没有可执行的产品实现权限。

## 历史检查点（2026-12-21，Studio V0.2 完成并进入 Core 嵌入式适配评估）

当前 main 经最近提交核对为 `b47e7958fdaadff25f07eb39287595e95e44f013`，即 Studio V0.2 最后一项产品 PR #100 的 merge commit。Studio V0.2 五项功能已全部普通合并，阶段预算 5/5，旧授权结束、不自动续期；Issue #95 已添加最终交付记录并关闭。新阶段综合入口为 Issue #101：[UIM Core 嵌入式适配与 Studio 工程验证平台建设](https://github.com/zwdjoin/uim/issues/101)。

Studio V0.2 功能交付：V02-1 实验库容量与保留预览 PR #96（merge `895666ff1b08bae1b64f0d0427cbd56358a88722`）；V02-2 归档/导出/恢复 PR #97（merge `c5ca2147f4b96430a7a46dcd7a1095587cda3a95`）；V02-4 场景编辑器 PR #98（merge `1a679e686377b9771581e60a7025a9e0e0741c9b`）；V02-5 仿真暂停/继续/虚拟步进 PR #99；V02-3 证据保护清理 PR #100（merge `b47e7958fdaadff25f07eb39287595e95e44f013`）。注意 PR 编号与 V02 功能编号不完全一致。最终 Head 的必要 CI 和独立评审按各 PR 检查点通过；macOS skipped/deferred，不计通过。V02-3 旧库及归档记录默认 unknown 并保留，只有显式人工分类为 ordinary 的过期记录可在快照重验及事务保护下逐条清理。

Studio V0.1 产品功能此前已交付，见 Issue #89 与 PR #90–#93。Core 复杂场景阶段五项产品功能已交付，见 PR #79、#81、#82、#85、#86；PR #84 为缺陷修复，PR #87 为阶段收尾记录。Core-only Linux C11 构建和真实生命周期 smoke 已有证据，但 MCU 交叉编译、Renode 固件仿真和真实硬件验收尚无证据。OpenSSL Crypto 仍是 Core 的直接依赖，密码学后端解耦及 MCU 资源影响需要评估。

Issue #83 MCU/Renode Backlog 继续保持 Deferred；不得据此启动固件或硬件实施。Issue #101 首先授权评估、设计和规划，不授予产品代码、固件、硬件、合并或发布权限。新阶段优先完成正式 REQ/TC/DAG/Gate 与产品实现差距对账、Core MCU/密码学适配评估、Renode/工具链选型、Studio 工程验证路线及 MAEF v0.5.2 实际调度能力核查。正式 REQ/TC/DAG/Gate/M0/M1/M5 状态不因 Studio 产品 PR 自动改变；MAEF Runner/Lease/Fencing 仍未验证，Progress revision 35 历史 NEEDS_REVALIDATION 保留。

接手时必须重新核对 main、PR、Issue、工作区和授权；本检查点记录的是 2026-12-21 的交付状态，不代表之后未经核实的变更。

---

## 历史当前检查点（2026-12-18，复杂场景仿真与嵌入式准备阶段已结束）

`main` / `origin/main` 已通过 PR #86 普通合并更新至 `456bf394570e546293854e800af1472a1d16d291`。PR #86 最终 Head `9620ad03cca1e1f16b69bc1709d159a8f801deec` 于 `2026-12-18T08:45:42Z` 合并；Ubuntu bootstrap、product-batch、ASan/LSan、UBSan 均通过，macOS skipped/deferred、不计通过。五项产品功能与产品功能 PR 交付均为5/5，阶段授权已结束；原截止 `2027-01-01T00:00:00Z` 未改变。

功能一至四由 PR #79、#81、#82、#85 交付；PR #84 是多跳调度缺陷修复，不计产品功能 PR。温度/湿度/气压真实 Provider/Capability 跨设备闭环由 PR #82 完成，结果、测试日志与SHA256见 `engineering/reports/product-mvp/complex-scenario/heterogeneous-environment/RESULT.md`。功能五由 PR #86 完成：独立 C-only Core build、真实 Core 生命周期 smoke demo、依赖矩阵及限制见 `engineering/reports/product-mvp/complex-scenario/embedded-platform/RESULT.md`。

Linux strict C11/C++17 全仓 Debug、ASan/LSan、UBSan 均69/69；Core-only 三类构建 smoke 各1/1。PR #86 独立评审发现的失败清理顺序及allocator alignment问题已修复，最终复核无阻断。OpenSSL Crypto直接依赖仍未抽象；无交叉工具链或目标硬件，不声称MCU/嵌入式Linux构建或硬件验收。macOS继续延期验证。

五项交付 PR 为 #79、#81、#82、#85、#86；PR #80 是恢复文档，PR #84 是缺陷修复，二者不计产品功能 PR。下一阶段产品实现需新的明确授权。正式 GATE、DAG、REQ/TC、M5任务和里程碑验收状态不变；MAEF progress revision 35、历史 `NEEDS_REVALIDATION` 与 MAEF #117保留。

## 历史阶段检查点（2026-12-17，分布式任务管理 PR 准备）

当时主线为 `d4207441f52681b407fe143ddda61d7e42843591`，功能一/二已合并，功能三在分支 `feature/distributed-task-management` 实现。该时点 2/5、57/57 本地验证及 PR 待创建状态现已被上方 PR #75 合并事实取代；历史证据保留在功能三原报告目录。

## 历史阶段检查点（2026-12-17，分布式自主协作启动）

主线 `main`/`origin/main` 已更新至 PR #74 merge commit `d4207441f52681b407fe143ddda61d7e42843591`。新阶段批准五项功能，已集成 2/5；限定本地执行例外有效，不改变正式任务、DAG、REQ/TC、GATE-M0/M3 和正式验收。PR #74 交付真实 Core 资源快照及基于现有认证多跳消息的有界远端资源查询/缓存；本地 Debug、ASan/LSan、UBSan 全仓 CTest 各 54/54，原始日志和 SHA256 在 `engineering/reports/product-mvp/distributed-autonomous-collaboration/distributed-resources/`。精确 Head `71d17fc285b265405640feda7f4acfd76ff185e4` 的 Ubuntu Bootstrap、product-batch、ASan、UBSan 检查通过；macOS skipped/deferred，仍为延期验证。当前分支 `feature/distributed-task-management` 以 PR #74 merge commit 为基线，继续功能三。正式验收状态不变。

## 历史阶段检查点（2026-12-17，低功耗网络与动态拓扑阶段已结束）

主线 `main` / `origin/main` 为 `66ef4da08468b9259b01f1e734302cb5332e7092`。PR #71 已普通合并，授权的五个产品功能交付计数 5/5，阶段授权结束、不自动续期。精确 Head `f1043193473cc98e85508deeb441131dc666e7a1` 的 Bootstrap Ubuntu、product-batch、ASan、UBSan 均通过；macOS 跳过，保留延期验证 Backlog。Debug、ASan/LSan、UBSan 全仓 CTest 各 51/51。100 Core Ring 和并发远程 Capability 实际数据及原始证据见 `engineering/reports/product-mvp/dynamic-topology/concurrent-remote-capability/RESULT.md`。后续产品研发需新的明确授权；正式 GATE-M0、DAG、REQ/TC、任务状态和 M0/M1 验收不变。

## 历史阶段检查点（2026-12-17，最后一项并发网络验证）

主线 `main` / `origin/main` 为 `ece0f6e0fa88f31bbd48021e554b571f9f8837ef`，功能四 PR #70 普通合并后阶段计数为 4/5。当前 `feature/concurrent-remote-capability` 验证功能五：真实 C11 Core 多调用者、多 Provider 并发远程 Capability 及 1/2/10/100 Core Ring 网络。Debug、ASan/LSan、UBSan 全仓 CTest 各 51/51；100 Core 关闭成功，功能与证据见 `engineering/reports/product-mvp/dynamic-topology/concurrent-remote-capability/RESULT.md`。PR/远端精确 Head CI 尚待完成；macOS 继续延期验证，不记为通过。授权不得晚于 `2026-12-31T00:00:00Z` 且五个产品 PR 即结束，不延期。正式 GATE-M0、DAG、REQ/TC、任务状态及 M0/M1 验收不变。

## 历史阶段检查点（2026-12-17，多设备网络互联）

当前主线 `main` / `origin/main` 为 `5a09046e4850ae2b097cb0ff57e7c794dd2fcd1a`，PR #63 已普通合并。阶段授权保守截止 `2026-12-30T00:00:00Z` 或四个独立产品 PR 孰先，四项均已交付并合并，计数 4/4，阶段授权结束、不自动延期。PR #64 最终 Head `b1f0106583eae77dbb19b3d18603abdf239153d8` 普通合并，merge `66b6337345a6857b28e7e7eeba8f529e02a8d212`；本地 main 已快进。第四项真实网络测试覆盖 2/10/100 Core；独立 CLI 支持 1/2/10/100。100 Core 全部创建/关闭，远程 Capability 查询与温度调用成功，201 Provider 请求/响应、200 completion 消费、10,104 DES 事件、9,904 帧送达、0 丢帧、0 待处理包；三次 deterministic digest 一致。Debug、strict C11/C++17、ASan+LSan、UBSan 全仓 CTest 各 46/46。细节及原始证据见 `engineering/reports/product-mvp/network-stage/network-scale/`。

PR #62 macOS Runner 在分配前取消、无测试步骤，属于基础设施故障；旧 Head targeted rerun 后续通过。最终 Head 的 macOS 检查为 skipped/deferred，按维护者策略列入 Backlog，不记为通过；Ubuntu、产品测试、ASan/LSan、UBSan 和独立评审要求保持。正式 GATE-M0、DAG、REQ/TC、任务状态和 M0/M1 验收结论不变。

## 项目历史快照（较早记录，仅作历史）

## 2026-12-16 CAP-001 限定产品实施

主线为 `67efb143de7148ec5ff8041fef17d675731220ab`，CORE-008 PR #57 已普通合并，当前阶段 4/5。CAP-001 在分支 `feature/cap001-capability-instances` 开发，使用已批准的十条产品路径；STOPPED Provider unregister 的最小兼容修正限于 `core/runtime/core_runtime.c` 与 `tests/core/test_provider_registry.c`。原授权期限保持不变，当前阶段没有延期。

维护者批准 STOPPED 后只读查询及满足完整资源安全条件的 Provider unregister 清理；禁止 STOPPED 后 register、replace 或恢复生产。活动 Capability、Source/queued Trigger、Operation、未消费 completion、Provider request/cancel、UNKNOWN/未确认静默或 endpoint 在途访问时注销返回 BUSY，状态保持不变。候选契约修正 SHA256 为 `88096ab10f21c4af5037d0956e72a8a11cbf1e18be99852454435a6902833fde`；原 PR #53 基线仍保留在 AUTHORIZATION.json。

实现提交 `c27dd33f7aabc00d5b2e79e81f6a6e58bf05f841` 的本地 Debug、ASan+LSan、UBSan 全仓 CTest 各 31/31；真实 1/2/10/100 Core 仿真规模测试重复执行并成功停止、排空和关闭。MAEF progress revision 16 VALID；测试日志 SHA 在 AUTHORIZATION.json 中。独立技术评审在精确实现提交上 PASS；Runtime-wide drain 缺口已修复。PR #58 最终 Head `965c6e1ea7d84826af630778cdbb2d8a1063b944` 普通合并，merge `c6d64406a62e1d30b6cbc716b37e3453d955acaa`；本地 main 已 fast-forward。PR-triggered CI run `49823357014` 全绿。结果属于当前产品切片验证，不改变正式任务、DAG、GATE-M0、REQ/TC 或 M0/M1 验收状态。Host route table 未修改。阶段交付计数 5/5，当前阶段结束，不自动延期。MAEF progress recover 对历史 merge checkpoint 的 NEEDS_REVALIDATION 保持原状，MAEF #117 在上游处理。

## 2026-12-13 真实 Core / Simulator 阶段复评

当前 `main` / `origin/main` 为 `b618a5e041a2879d1759baa4e3656e6567da64fa`。新集成阶段产品 PR 计数 3/3，阶段已结束，不自动续期。PR #49/#50/#51 均普通合并；实现 Head 分别为 `9a76ab6bdd95081ff42cf324e1844eb5b9265cd6`、`d63e9ef86a335698169d3a33ea641f4cc7039578`、`0c5c7b551940466f52f45dd250a84b3d97408ae3`；合并提交分别为 `f3e0853e1b7388a6fde47cb62ff3212bdc19fc62`、`00f6c3db31d1690bf301e3a31d9dab85775c13ef`、当前 HEAD。三项精确 Head 的 Debug/ASan-LSan/UBSan 测试记录与独立评审均在各自 PR；PR #51 原始 CTest 输出及校验和见评论 `issuecomment-7669790344`。本轮未重跑无关全量测试。

产品主线现有真实 C11 Core、Provider Operation ABI、周期 Producer、C++17 Runtime Host、DES、HAL-001 和虚拟温度 Provider。当前没有非 CTest 的独立产品仿真 CLI；现有 acceptance 场景仍是 candidate/unfrozen 的网络场景，节点数量不是实际 Core 数。两 Host 已有集成验证，10/100 个真实 Core 尚无测量证据。下一阶段五项独立候选契约、各自精确最大路径、行为、验收和独立评审见 `specifications/candidates/sim-hal/{SIMULATION-SESSION-DEMO,SIMULATION-HOST-LIFECYCLE,SIMULATION-REAL-CORE-SCALE,CORE-008-PROVIDER-REGISTRY,CAP-001-CAPABILITY-INSTANCES}-CANDIDATE.md`。授权记录登记最终 SHA-256 映射。顺序为 Demo/Session → Host 生命周期 → 1/2/10/100 实测 → CORE-008 → CAP-001；全部待集中批准，不授权产品代码。

CORE-008 正式依赖 CORE-001/003/GATE-M0；CAP-001 依赖 CORE-008/GATE-M0。两任务的 REQ/TC 仍为 proposed、不可执行；不增加正式 DAG 边、不修改任务写入范围，不将局部实现等同正式验收。M0/M1 状态保持。保存的 2026-11-28 M0 审计仍显示规范缺失、候选 TC 不可执行及 uint64 Schema 越界、时间域映射缺口；本轮未重复审计。

本轮 MAEF 原生 `progress record` 将 `.maef/progress.json` 更新至 revision 9 且账本 `VALID`；远端 `progress recover` 仍报告 `NEEDS_REVALIDATION`，因为其 checkpoint freshness 无法将 main merge commit 唯一匹配到单个 PR 历史（`NO_EXPLICIT_PR_REFERENCE_FOR_CHECKPOINT`）。远端 main 与本地 HEAD 一致，三项 PR merge 已独立核实；未知状态未伪称通过。MAEF 正式 Runner/Skill 自动加载未验证。本轮未开始产品代码、未新增测试文件、未开 PR；下一阶段需新的明确授权，建议生效后 14 天或 5 个独立产品 PR 孰先，计数从 0/5 开始。
以下 2026-12-12 及更早内容保留为历史快照，不代表当前状态。

> 2026-12-12：PR33已集成；CORE003私有句柄PR34已交付、待最终门禁，测试及授权边界见HANDOVER首节与core-003/RESULT.md；下方旧记录保留。

## 2026-12-12 MAEF 迁移与恢复检查点

本轮仅授权 MAEF 框架迁移、兼容调整、测试、提交和创建 PR；禁止合并迁移 PR、产品研发、需求范围变更、删除历史。迁移报告和实际命令证据见 `engineering/reports/maef-migration-20261212/README.md`。迁移基线 UIM `ad464d1be500d92afe95cc4b1bbbf2075ff5d3d5`；后续 GitHub 状态以实时 PR 为准。

恢复时先读取本节，以下日期较早的摘要保留作历史，不可当作当前状态：CORE-001/002 已在主线；PR31 已合并（merge `835d89e52097f89652c1e0182c53e277a49f33a4`）；PR32 批准 CORE-003/004 的两个独立限定 L-B 实施范围，仅有契约记录、尚无对应产品实现。批准原文见 `specifications/candidates/core-freeze/CORE-003-004-HANDLES-QUEUE-APPROVAL-CANDIDATE.md`（以实际文件名和 PR32 核对）。M1 阶段 L-A 例外保守截止仍为 2026-12-16T16:00:00Z 或六个产品 PR 孰先，现计1/6；旧 S4 阶段授权已到期。下一产品任务为 CORE-003 私有安全句柄，随后 CORE-004 私有有界队列；执行前核对 PR32 专门批准、五路径、依赖和阶段期限。本迁移不执行这些产品任务。

15份原规范缺失/未冻结、80项正式 REQ proposed、候选 TC NOT_RUN、正式任务 CREATED/proposed/BLOCKED_PENDING_DEFINITION、M0/M1 未验收及 MAEF adapter/Runner unverified 均不变。局部批准例外不改正式门禁，也不产生 lease/revision/fencing 或 ACCEPTED。开放旧 PR1/6 保留。项目 AGENTS、Codex 配置与既有历史记录受保护。

# 项目状态

## 历史阶段检查点（2026-12-17，大规模低功耗网络与动态拓扑）

批准基线 main `8af70e56315a038fe5eeb5ee8cb4ef82dfefec88`。五项产品功能按拓扑/性能基线 → 多跳 → 动态拓扑恢复 → 休眠唤醒与虚拟能耗 → 并发远程调用及规模验证实施；期限为 14 天或五个独立产品 PR 孰先结束，保守截止 `2026-12-31T00:00:00Z`，不延期。功能一 PR #66 已普通合并至 `c53b27d9d835e4cc2430d6775f53515d8ed7ffba`，当前阶段产品功能计数 3/5（功能一至三已合并）。授权详情见 `engineering/recovery/product-mvp/AUTHORIZATION.json#large_low_power_dynamic_topology_stage_authorization`。

MAEF 正式调度不可用时，维护者批准的限定原生执行例外仅覆盖这五项功能；不生成 lease/revision/fencing，不改变正式任务或验收。功能二实现提交 `ebf659ab073aa836b1db63edee3228c11a302aef` 已经 PR #67 普通合并，最终 Head `11b1aea267ab55727ea010f930ae00355a2de69b`，合并提交 `2b340030c321c93d609fd0a0c24feb7927265d78`。路由最终地址为 16-byte Device ID，端到端 Ed25519 签名覆盖目标 ID、消息类型及负载；Locator 只用作已认证邻居的逐跳地址；路由响应由目标自身签名并匹配发现请求。独立安全评审通过，Debug、ASan+LSan、UBSan 全仓 CTest 各 51/51。PR-triggered CI run `50007641581` 和 push run `50007638280` 的 Ubuntu、产品批次、ASan、UBSan 均通过；macOS 为 SKIPPED/延期，不记为通过。分支保护详情 API 返回 403，未读取全部规则。阶段计数 2/5，当前转入功能三动态拓扑与恢复。多跳 Capability 业务闭环、低功耗和并发调用仍待后续切片。证据见 `engineering/reports/product-mvp/dynamic-topology/multihop-device-id/`。正式 GATE-M0、DAG、REQ/TC、任务状态及 M0/M1 验收不变。

功能三动态拓扑通过 PR #68 在精确 Head `b62a29ac24c7de2b43d0a107824d0f8755739753` 普通合并，merge commit `ca1eb16249741653fdf6667352ef36be1ec3ab18`；阶段计数为 3/5。新增预配置 Core 成员在线/离线控制，源/目的成员及有向链路代次绑定排期帧，快速离/重入或断/复链均丢弃旧帧。独立评审通过；Debug、ASan+LSan、UBSan 全仓 CTest 各 51/51；最终 Head Ubuntu bootstrap/product-batch/ASan/UBSan 成功，macOS skipped/deferred。原始证据见 `engineering/reports/product-mvp/dynamic-topology/dynamic-membership/`。多跳安全复核未发现生产代码阻断；测试提交 `23f531a31b623023a5bbcaa04f305b3d6ec080b9` 补充旧会话 proof 与环形重复发现负测，局部三套全仓测试各 51/51，独立评审通过。测试专用 follow-up PR #69（https://github.com/zwdjoin/uim/pull/69）已创建，当前仅含测试与证据，不计为产品功能 PR；最终 Head CI 通过后普通合并并继续功能四。正式验收状态未变化。

## 历史阶段检查点（2026-12-16，多设备网络互联）

主线及 `origin/main` 为 PR #61 普通合并提交 `67eb6a857208bdcc6c68a7e61edd4f6cfc0bd588`。授权为 14 天或 4 个独立产品 PR 孰先；确切原始消息时间未暴露，保守截止不晚于 `2026-12-30T00:00:00Z`。产品 PR 计数 2/4，第一切片 PR #61 已合并，第二切片在 `feature/identity-neighbor-discovery` 开发。局部实施不创建 MAEF lease/revision/fencing，正式 GATE-M0、DAG、REQ/TC、任务状态及 M0/M1 结论不变。

第二切片新增 Core Identity C ABI 与 Ed25519 签名/验证、可信身份表、签名 Hello 邻居发现、64 位重放窗口及邻居租约；VirtualNetwork 将广播帧按直连边定序扇出，Core 只处理经过认证的逻辑消息，不依赖拓扑。Session 使用隔离的仿真测试凭据。PR #62 的产品实现提交为 `27d3556e8f1ec7373fd9c39d9203b2b7bde28618`，本地 Debug、strict C11/C++17、ASan+LSan、UBSan 全仓 CTest 各 40/40；独立安全/API 评审及广播哨兵修复复核通过。原始证据及 SHA 位于 `engineering/reports/product-mvp/network-stage/identity-neighbor-discovery/`。精确 Head `faf2339f81e61c866cda890c8cdda8a0cae677d6` 的 Ubuntu、product-batch、ASan 和 UBSan 已通过，macOS 首次 job 在 runner 未分配时取消；其 targeted rerun `153947579224` 后来成功。维护者批准将 macOS 保留为本阶段非阻塞验证：PR/push 中该 job 显示 skipped，workflow_dispatch 仍能运行相同 macOS 测试；未执行/取消均记录为延期，不算通过，列入 Backlog。相关 CI 配置更新不计产品 PR或延长授权。PR #62 精确 Head `9e038e422652189aaea539cf05429b0c59c6d8fe` 已普通合并，merge `910afa8e40cbbf0a81ae1c2e79ddd22d54c2f5b7`。最终 CI Ubuntu bootstrap、product-batch、ASan、UBSan 均通过；macOS 为 `SKIPPED`，兼容性验证列入 Backlog。主线 commit 的 workflow_dispatch run `49970209100`（macOS job `154026329871`）全部成功，证明保留路径可运行，但不是最终 PR Head 的验证。阶段计数保持 2/4，授权期限未变，正式验收未发生。

## 2026-12-16 多设备网络阶段交接

当前继续身份绑定与邻居发现，之后是远程只读受限 Capability，再进行 1/2/10/100 个真实 Core 网络闭环验证。禁止多跳、真实无线、生产密钥管理及不可逆远程执行。MAEF 正式调度不作为局部例外前置条件，不补造任何凭据。

---

## 历史阶段检查点（2026-12-03，main 99b9583）

PR #30 已合并，最新主线 `99b9583be7cfa30ab98e46e0fcd980cee85ead95`；PR #29 的 CORE-001 生命周期/C ABI 已在此前进入主线。当前 M1 阶段授权见 `engineering/recovery/product-mvp/AUTHORIZATION.json#m1_stage`，保守截止 `2026-12-16T16:00:00Z`，六个不同产品功能 PR 或到期孰先复评。已交付1个产品PR（PR #31，计数1/6；OPEN、未合并）。

本轮 CORE-002 具体 L-B 已由维护者批准，批准包精确绑定候选文件 SHA-256 和 Git blob SHA-1，授权八个产品路径以及 CORE-001 生命周期补强；公共 C ABI 保持不变。CORE-002 产品实现提交 `55e2f13`、memory.c 可移植性修复 `7301cb79` 和 test_memory.c 头文件修复 `3606f766` 均在 PR #31（OPEN、未合并），计数1/6。push CI run `47128769897` 的 macOS job 实际 checkout PR Head `ea3da975`，因 test_memory.c 仍 include `<uchar.h>` 失败；已在授权测试路径修复。修复后本地 Debug/ASan/UBSan 根 CTest 各6/6，PR 最新 Head 的远端 CI 待重跑。S1–S4实验回归15/15、1/1、2/2、19/19仍为实验。原始命令和日志见 `engineering/reports/product-mvp/m1-stage/core-002/`。

正式任务、REQ/TC、source_manifest、GATE-M0及完整M0/M1/L-C均未改。没有真实初始化动态资源，C2/C5/C6-init-failure仍为N/A。MAEF正式Runner及宿主自动加载来源仍UNKNOWN，不伪造凭据或ACCEPTED；没有后台执行器。

以下为历史时点快照，保留原文，不作为本轮实时状态。

## 当前真实状态（2026-12-03，origin/main 6fa9d64）

PR #28 已以 `6fa9d64656ce97b7cfad69a477811c36147d7abc` 合并。CORE-001 首片已在分支 `feature/core-001-device-lifecycle` 实现并提交为 `369a5180c2ff0d90c8af1394e3e6601c678abeb2`；产品 PR [#29](https://github.com/zwdjoin/uim/pull/29) 为非 Draft、尚未合并，最新评审/CI以 PR 页面为准。实现限授权九路径：C11 opaque ABI、每实例有界控制块、同步生命周期、默认构建与 C/C++ ABI/生命周期测试。strict、ASan+LeakSanitizer、UBSan 三套本地完整 CTest 各5/5；C2 init分配失败及C5 FAILED清理/重建为 N/A，因为本片没有真实 init 动态资源和可达的失败状态。详细命令、原始日志 SHA 与独立评审见 PR #29 描述。

单批授权见 `engineering/recovery/product-mvp/AUTHORIZATION.json#core_001_batch`。正式 CORE-001/002 YAML 状态仍 `CREATED / proposed / BLOCKED_PENDING_DEFINITION`；CORE-001 单批实现不表示 ACCEPTED。source_manifest、正式 REQ/TC、M0/M1、L-C、strict exit 2 均保持原值。PR #29 不自动合并；CORE-002 未启动。

## 历史状态快照（PR #28 合并前）

## 当前真实状态（2026-12-03，origin/main b2dd37a）

本摘要记录时主线 `origin/main = b2dd37a3d66dbc7c9e86e7e636d79d4d805b880d`，PR #27 已合并。PR #28 的实时 Head/CI/合并状态以 [PR #28](https://github.com/zwdjoin/uim/pull/28) 为准；该 PR 正在提交授权范围内的候选契约修订与本地执行记录。维护者已正式授权 CORE-001 单批研发，授权基线为 PR#28 Head `638170be46866f869ed056b1a12fa7f8bcf657ef`；来源、候选摘要、期限和九个产品路径见 `engineering/recovery/product-mvp/AUTHORIZATION.json#core_001_batch`。满足独立复核及最新 Head CI 后按授权合并，再以真实合并后 main 开发。PR #1/#6 仍 OPEN、与 main 冲突，freeze-readiness 失败。

|层次|当前状态|边界|
|---|---|---|
|实验成果|S1 C11 Core/温度/CLI原型，S2双节点Mesh，S3多跳路由，S4能耗、休眠、路由、百节点分区和双桥恢复实验|复用既有实验及证据；不把 experiments 下内容当稳定产品功能/正式验收|
|产品代码|实验目录外尚无 Device Core 生命周期产品库；Provider Registry、正式 HAL Runtime Host/Virtual Discovery、产品级 Simulator/DES 尚未完成|CORE-001 已获单批研发授权，但须先完成 PR #28 修订、独评、CI 并合并；产品实现尚未开始|
|正式需求与验收|80项候选 REQ 仍是 proposed，80项候选 TC 仍 NOT_RUN/不可执行；source_manifest 中15份源规范仍未成为完整获批规范|候选规格和本轮测试设计不改变正式需求、source manifest 或验收状态|
|门禁|M0/M1 未正式验收；A01–A11、G0–G11保持；`tools/bootstrap/validate.py --strict` 仍固定 exit 2|单批批准或组件测试通过不能代表 M0/M1/ACCEPTED|
|研发授权|CORE-001/002 正式任务仍 CREATED/proposed/BLOCKED_PENDING_DEFINITION；正式 CORE-001 路径仍为 `core/runtime/**`|CORE-001 本地单批例外已批准，范围仅为 AUTHORIZATION.json 登记的九个精确文件；不改变正式 task YAML 或 CR-M0-002/006 其他范围|

### 已确认知识映射修正

- REQ-046–050 归属分布式任务协作：模板任务、能力选择、任务资源预算、工作单元依赖及分布式协商。
- REQ-055 明确关联身份主体绑定；REQ-056–060 继续覆盖授权、安全及未知结果等领域。
- 研发路线依当前任务 DAG：CORE-008 Provider Registry → CAP-001 能力描述；SIM-001/002 → SIM-003 → SIM-004；HAL-002 Runtime Host 依赖 CORE-007 与 SIM-004；HAL-003 Virtual Discovery 依赖 CORE-008 与 HAL-002；CAP-002 自动发现依赖 CAP-001 与 HAL-003。上述正式任务状态仍未改变。

MAEF 实时 `origin/main` 为 `2437bf577a094209dbb700b5b234965d7a327522`（PR #27 merged）；该提交 `skills/maef-native-development/SKILL.md` SHA-256 为 `89f2929458525762d90e151db1de9f2b8fd64e4136aff1f1bbebc55b17fcd7d4`。UIM 项目副本 `.agents/skills/maef-native-development/SKILL.md` SHA-256 为 `7fa702d3eaff5964c9eefe0286a2dbca6941ecc8ce3d198c1ad7231c6b69f761`，本轮未同步或覆盖。会话中读取的云 Skill 资源 `skill://plugins_6b0ebdf2b2e48191b42ba2ddd3359319/maef-native-development/SKILL.md` 未暴露对应 Git 提交/版本，宿主自动发现来源仍 UNKNOWN；环境未发现 MAEF CLI。正式 MAEF Runner 未验证。不得伪造 revision/lease/fencing/ACCEPTED。

PR #28 评审材料与维护者决议记录见 [审批入口](specifications/candidates/core-freeze/README.md)。历史状态章节保留原文，作为当时快照；其 SHA、PR 和任务状态不覆盖本节当前检查点。

---

## 历史协作及状态记录
## 2026-11-29 MAEF 原生协作进度试用

本轮在独立分支进行 MAEF 文件协作/进度账本接入准备，首个集成提交 `095a3d5e41ac9c50fafc814bdd950bf4676ddf75`；账本 revision 2 于 `97a831a237065c31940e12684c38e8821ccd29ae` 关联该提交。MAEF `origin/main` `e08744d7d82b7ac58d60ac36cff3db7cae13dd60` 含 `progress` CLI 与只读恢复；项目级 Skill 和 `.maef/progress.json` 试用记录及验证证据见 `engineering/reports/MAEF_NATIVE_PROGRESS_TRIAL/README.md`。账本只记本次用户授权的接入变更，任务/测试集合为空；没有伪造获批任务。

MAEF Skill 文件来源摘要已核对；Codex CLI 实际 Skill 调用因模型请求超时未验证。MAEF `project-sidecar` 仅 plan-only，未应用框架锁/模板；项目引用受控更新缺口仍阻塞该部署路径。`engineering/framework.lock.yaml` 和 `engineering/maef_adapter.yaml` 保持原状态。M0/M1、规范、产品代码和验收结论均未改变；M0仍未正式验收，产品研发未获放行。

更新时间：2026-11-28（Asia/Shanghai，历史快照）。
当时记录为M0整改、manual_m0_only，正式M0验收BLOCKED，并写有“产品研发未开始”。该句已被后续 S1–S4 实际交付取代，仅保留为当时快照，不代表当前产品状态。
24项既有M0任务已细化交付及候选验收定义，权限扩展CR未批准。uint64候选Schema和数据驱动候选门禁8项测试通过；正式Schema/ABI/strict/CI不变。
真实MAEF 0.2.5已定位，离线框架49项及参考契约26项取得通过记录；构建来源为开发夹具，UIM尚未适配或签名授权。
Codex实际Skill读取、JSONL和结构化输出夹具完成；角色激活/恢复及UIM真实Runner闭环仍未验证。
15份完整规范仍缺失，80产品测试仍候选不可执行；A01至A10为P0且未正式关闭，A11延后产品阶段。
计划与恢复入口：engineering/M0_REMEDIATION_PLAN.md、engineering/reports/M0_REMEDIATION_STATUS.md、engineering/M0_ACTION_ITEMS.yaml和CR-M0-001至005。
未启动正式调度；本摘要不是MAEF状态数据库或验收receipt。

## 2026-12-01 能量感知路由实验进展

PR #16（基础能耗）和 PR #17（日常/正式 CI 分层及 S1 CLI 覆盖）已合入 main，对应主线 CI 通过。PR #18（设备休眠/唤醒）仍待集成；其余产品检查通过，但 macOS bootstrap 曾被取消并正在重跑。当前集成环境无法读取 GitHub 仓库分支保护配置，合并前仍需确认 required checks 和合并要求，因此未擅自合入 PR #18。

当前分支 `feature/s4-energy-aware-routing` 在 PR #16 能耗实现基础上增加实验级可配置 `EnergyRouter`、本地接收的路由广告、按路径逐跳 Mesh 传送、下一跳故障后的本地广告失效，以及 4 节点菱形和 100 节点环对照 Demo。4 节点场景中能量感知方案成功投递20/20，最短路径5/20；每成功投递能耗分别345与790 μJ（约下降56%）。100节点环的100条负载中，能量感知方案100/100，最短路径12/100；按成功投递能耗约7,529与8,483 μJ（约低11%）。因为能量方案成功传送更多消息，其总能耗更高（752,900 对 101,800 μJ），不能据此宣称总能耗或长期生存期改善。相同场景重放结果一致。

边界：路由广告和完整路径目前由实验场景夹具预置；本轮验证的是设备基于本地收到的广告选择端到端路径、虚拟 Mesh 实际逐跳转发，不是完整自主分布式路由发现或每个中继独立重选。只验证4节点菱形与100节点环的短负载，不代表长时间、多拓扑网络寿命结果。网络级休眠协调仍未实现。Debug/ASan/UBSan 本轮 S3 各2/2、S4 各6/6；详细日志和结构化输出见 `engineering/reports/product-mvp/s4-100network/run4/`。

正式 S4、M0/M1 状态不变。下一步完成 PR #18 的 macOS 检查及仓库合并要求核对，然后在本实验分支基础上继续分布式路由发现、网络休眠协调和多拓扑长期实验。
# 当前状态（2026-12-24，WP3-C1-A Shutdown/Join 修复待 PR 门禁）

- Issue #124 的 WP3-C1-A 授权仍限 14 天或 2 个产品 PR；PR #125 已合并（merge `00cba6513dac36968347c9e3bfbb7a8731bb5bb3`），#126 为最后一个可用产品 PR。Shutdown/Join 产品修复已获维护者单独授权，当前在原 UDP Adapter worktree，尚未提交/推送。
- 已核实 3072 B UDP RX 栈不足导致 Zephyr UsageFault，扩大为 6144 B；并在 Owner wake/stop 释放 gate 后 give semaphore。Host CTest 72/72、Zephyr nRF52840 clean build、Renode 100/100（100 基础生命周期、300 Dispatch 生命周期、100 双向真实 Core UDP 交换）通过。静态 RAM 104544 B、Flash 205116 B；最终运行时峰值 RAM/线程栈高水位 UNKNOWN。
- 独立本地源 Review PASS；GitHub formal Review 和精确 PR Head CI 尚未运行，WP3-C1-A 仍 PARTIAL，不能标记验收完成。完整证据和 SHA 见 `engineering/reports/product-mvp/wp3-c1-a/UDP-SHUTDOWN-JOIN.md`。
# 当前状态（2026-12-24，WP3-C1-A 集成完成但验收仍 PARTIAL）

- WP3-C1-A PR #126 已普通合并：Head `d3b175f331452a814ca6647a470be7d871040a54`，merge/current main `5d60bf87f715bb4942876913bc40a4e9687d134e`。所有 PR 必需 CI PASS；macOS Bootstrap skipped。merge 后 main push CI Bootstrap `51517437207`、Studio UI `51517437217`、Zephyr Core-only `51517437238`、Studio `51517437295` 均成功。
- 本地验证包括 Host CTest 72/72、Zephyr nRF52840 clean build/link、Renode 100/100 完整固件运行（100 基础 Owner 生命周期、300 Dispatch 生命周期、100 双向 Core/UDP 闭环）；独立 source Review PASS，精确 Head 评审评论见 PR #126。Flash 205116 B、静态 RAM 104544 B；运行时峰值 RAM/栈高水位 UNKNOWN。
- 仍为 PARTIAL：UDP 发送失败关机及 socket close 与活跃 RX callback 竞态未独立故障注入验证。#124 产品 PR 预算 2/2 已用完；进一步产品测试需要维护者新增授权。真实 MCU、RF、功耗、MAC ACK、6LoWPAN 和多跳均未验证/未实施。
- 详见 `engineering/reports/product-mvp/wp3-c1-a/UDP-SHUTDOWN-JOIN.md`。正式 REQ/TC/DAG/Gate/M0/M1 未变。

## 当前状态（2026-12-24，WP3-C1-A.1 本地故障注入验收完成，PR 门禁待完成）

- Issue #128 授权范围内，sendto failure、RX-active Close/Join、Join timeout 保留资源后重试各完成 30 次真实 Renode 固件循环并 PASS；随后代际隔离、双向 UDP/Core loopback PASS。Host CTest 72/72；Zephyr 产品配置与测试配置均 clean build/link PASS。
- 资源实测：产品 ELF Flash 205240 B、静态 RAM 104544 B；Owner stack 8192/4368 B、RX stack 6144/3968 B；Core pool peak 7488 B / capacity 16384 B；queue peak RX 4/4、TX 1/4。总体运行时 RAM peak、net buffer 历史峰值 UNKNOWN；未命名线程不作网络角色推断。
- 详细验收、复现命令和证据 SHA 在 `engineering/reports/product-mvp/wp3-c1-a/UDP-FAILURE-LIFECYCLE-ACCEPTANCE.md`。还需最终独立 Review、精确 Head CI 和正常合并；WP3-C1-A 仍 PARTIAL。正式 REQ/TC/DAG/Gate/M0/M1 状态不变。


## 2026-12-24 WP3-C1-A.2 IPv6 UDP adapter handoff (Issue #130)

Working branch `feature/wp3-c1-a2-ipv6-peer-endpoint`, based on current main/PR #129 merge `7f3eb937449cc0e3ad0996038eb0031d8c0a2168`, in `/workspace/uim-wp3-c1-a2`. The change adds an optional Zephyr IPv6 UDP adapter with static opaque-locator-to-endpoint mapping, exact frame source locator/address/port checks, link-local scope validation, and Core payload support through 1024 B (1080 B complete frame). IPv4-only configurations remain buildable and keep the previous 64 B Core message cap. Core public API/ABI and Wire Format are unchanged.

Validation on the exact implementation: Host Debug CTest 73/73; nRF52840 IPv6 product and test-hook clean builds; IPv4-only nRF52840 clean build; final Renode Robot PASS. E2E used real Zephyr and UIM Core instances over IPv6 loopback: 56 B, 512 B and three 1080 B frames, five peer Core replies and five local `DeliverAt` successes; an incorrect source endpoint was rejected. Existing IPv4 E2E and Issue #128 lifecycle injection (30 repeats per lifecycle case) passed. F1 RX-thread mapping is now based on the named `uim_udp_rx` thread and matched exactly once. Runtime total RAM peak and network-thread high-water remain UNKNOWN; this is not physical nRF52840, wireless, or 6LoWPAN verification.

Independent read-only review passed on exact Head `70d4a1261483c499103ad712ee77b9d23840346b`; the reviewer rechecked the committed tree and manifest. PR [#131](https://github.com/zwdjoin/uim/pull/131) was squash-merged after all required PR checks passed. Merge SHA and main HEAD at integration: `2f634fd9faf82f7d928aa0a088ea8cdc325e95bc`. The required PR checks included Zephyr Core-only, MCU crypto, Ubuntu bootstrap, Studio runtime/browser, worker and mesh ASan/UBSan, and product-batch; macOS bootstrap was skipped and is not counted as passed. Mainline push checks for the merge commit are being tracked separately from the PR checks. Issue #130 remains the only implementation scope; no C1-B/C2/C3 work and no formal REQ/TC/DAG/Gate/M0/M1 state change. Details, commands, artifacts and hashes: `engineering/reports/product-mvp/wp3-c1-a2/RESULT.md` and `evidence/`.

## 2026-12-24 WP3-C1-A.3 resource measurement (Issue #128 follow-on)

Current working branch `test/wp3-c1-a3-resource-measurement` is based on main `170b2cdadb6e29762e44ab1e334080e9767797a6`. The work adds only test-time resource instrumentation/reporting and two-peer stress coverage. Product build static footprint: Flash 208,212 B, RAM 138,720 B. Final measurement image: Flash 216,196 B, RAM 150,368 B. Both satisfy the 209,715 B linked-RAM budget; product static reservation leaves 123,424 B unused against the approved 52,429 B minimum reserve.

Three consecutive final-ELF Renode runs passed IPv4/IPv6, lifecycle, and two-peer five-exchange 1080-B Core/UDP paths, including exact thread-role match status and exact pool high-water: RX 9/16, TX 16/16, live=0 after shutdown. Renode stack high-water remains emulator-only. Whole-system runtime RAM is UNKNOWN; real-board RAM/Stack/network-buffer measurement is DEFERRED due no physical nRF52840 board. Evidence and SHA-256 manifest: `engineering/reports/product-mvp/wp3-c1-a3/RESULT.md` and `evidence/`.

Software measurement status is COMPLETE subject to PR #135 review/CI/integration. PR #133's earlier integration status is historical; PR #135 carries the corrected exact-counter evidence. No Core ABI, Wire Format, production UDP semantics, or formal REQ/TC/DAG/Gate/M0/M1 state changed. WP3-C1-B/C2/C3 not started.

### WP3-C1-A.3 integration update

PR [#133](https://github.com/zwdjoin/uim/pull/133) is merged; merge SHA/current main `ff003a55c6cad63b400026477e550a54f02ec3b4`. Independent review and all required PR checks passed at Head `9748eeea5b34131e695f7d5c8ab71c099722fd33`. Main Push checks for Bootstrap Ubuntu, Studio, Studio Browser and Zephyr Core-only passed. Bootstrap macOS was skipped and remains unverified. WP3-C1-A.3 remains PARTIAL for UNKNOWN total live RAM high-water, exact network data-pool high-water and physical nRF52840 measurements. See the integration update in `engineering/reports/product-mvp/wp3-c1-a3/RESULT.md`.

## WP3-C1-B PRE12.1 调查状态

- HAL 基线 ACK-arm false 及 Renode Timer 语义与芯片/HAL 预期差异有直接证据；完整 2×2×2 矩阵已完成：baseline Timer 四格均失败；Timer stand-in 的 START-only 和 delay-only 均失败，START+delay 两次恢复 ACK 生命周期，故 Renode 因果充分性尚未确认。状态 ROOT_CAUSE_PARTIALLY_CONFIRMED；真实 nRF52840 UNKNOWN / BLOCKED_EXTERNAL_DEPENDENCY，PRE10 继续 BLOCKED。
- 56 B Core/UDP 应用双向交付不等于 MAC ACK 成功；大包 FRAG1 NO_ACK 后同步发送循环提前退出，未进入 FRAGN 构造。ACK 正常时 FRAGN 生成/重组尚未验证。
- 诊断 Trace OFF/ON 均可复现；ON 有 Flash/RAM 布局成本，不能声称零时序影响。临时 Timer/Copied-HAL 判别实验不是产品修复或硬件验收。未修改正式 REQ/TC/DAG/Gate/M0/M1，未启动 PRE10。
- 证据及 SHA：`engineering/reports/product-mvp/wp3-c1-b/pre12-1/`；独立 Review PASS，绑定报告内容 HEAD `5c3b225ba6117bae7835118d246a4b16d125e9f8`；当前提交只记录该 Review 并更新哈希。

## 2026-12-29 PRE12.2.6 MAC 实验

状态 PARTIAL / BLOCKED。隔离实验修正 CCA 请求拒绝分类，验证有界恢复，并定位重组缓存和 RX 描述符不足的级联影响。双节点 6/8、7/8、8/8 各 180/180 通过。多节点混合负载仍有缺失，6/8 无 pacing 为 0/30 全交付，8/8 为 29/30，6/8 加 pacing 为 27/30。候选未启用生产默认。真实双板 RF 和功耗为 BLOCKED_EXTERNAL_DEPENDENCY，产品时延和公平性目标待确认。PR #141 保持 Draft / OPEN，未合并，PRE10 未启动。详见 engineering/reports/product-mvp/wp3-c1-b/pre12-2-6/。
