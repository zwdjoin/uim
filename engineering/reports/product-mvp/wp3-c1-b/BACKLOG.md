## 最新持续验证与交付状态

PRE12.2.4 维持 PARTIAL / BLOCKED_EXTERNAL_DEPENDENCY。仿真候选、长测与剩余问题见 [交接](pre12-2-4/HANDOVER.md)。PR #141 保持 Draft / OPEN，PRE10 未启动。

---

# PRE11 当前状态

PRE11 诊断 hook、sidecar 和离线校验已在独立 worktree 建设。诊断完整性 Renode 3/3；ACK 成功链、FRAGN/reassembly、实体板 RF、独立 review 和 CI 仍待完成。产品无线验收维持 BLOCKED。详见 [PRE11 report](pre11/PRE11_PLAN.md)。后续先补充 ACK accepted/start/complete/match 与 FRAGN 重组可观测证据，再重新评估 PRE10；不得据本轮模拟结果启动产品无线修复。

---

# PRE6-FIX 专项修复

PRE6 12/12，扩展 20/20。Host 73/73、nRF52840、Renode IPv6/Ancillary 和 RADIO 18/18 通过。补丁限定 Zephyr socket ancillary，PRE10 仍 BLOCKED。见 [专项报告](pre6-fix/EVIDENCE_INDEX.md).

---

# WP3-C1-B proposed backlog

These are design candidates only. They are not formal READY tasks and have no product implementation authorization.

| Order | Candidate | Dependency | Scope | Acceptance gate | Current state |
|---:|---|---|---|---|---|
| 0 | C1B-PRE: qualify ACK/CCA model and exact Renode provenance | WP3-A/Renode work under separate authorization | No C1-B product code. Resolve default unicast ACK NO_ACK; show matching ACK and successful Zephyr TX completion; controlled CCA busy/clear; pin loaded assemblies | Positive end-to-end ACK and CCA evidence on reproducible exact model | BLOCKED/EXTERNAL; not authorized in C1-B scope |
| 1 | C1B-1: native Zephyr 802.15.4 + 6LoWPAN profile and small real Core frames | C1B-PRE for wireless PASS | platforms/zephyr sample config, narrow test config/harness | Clean target build; two actual Core nodes; static IPv6 peers; 56/512 B bidirectional DeliverAt; ACK required, CSMA-CA enabled, ALOHA disabled | PROPOSED; not READY |
| 2 | C1B-2: 1080 B Core frame fragmentation/reassembly | C1B-1 | Same platform/test paths; no Core/Wire/API change | Captured FRAG1/FRAGN; exact 1,080 B UDP/Core frame reassembly; byte-identical delivery; success and timeout release; bounded pool test | PROPOSED; not READY |
| 3 | C1B-3: multi-peer, lifecycle, resource and long-run closure | C1B-2 | Static peers, fault harness, resource evidence | B10–B15 matrix; 3 exact-profile E2E repeats; no unexplained leaks; link RAM profile within historical planning cap; hardware gaps labelled DEFERRED | PROPOSED; not READY |

## Integration recommendation

Use a maximum of three product PRs only if implementation produces three independently reviewable slices. Prefer two if C1B-1 can include small-frame E2E and C1B-2 combines full-frame plus resource/lifecycle closure. One PR is also valid if changes are inseparable. Do not modify PR #112 or count Renode Infrastructure changes as UIM product PRs without separate authorization.

Suggested future write set:

- platforms/zephyr/** limited to target sample/network configuration and adapter setup needed for native IPv6/UDP over IEEE 802.15.4.
- tests/platforms/zephyr/** plus narrow C1-B experiment/test harness/config.
- engineering/reports/product-mvp/wp3-c1-b/**, HANDOVER.md and PROJECT_STATUS.md for evidence/recovery.

Excluded: core/**, include/uim/**, Core public API/ABI, Core Wire Format, Nordic driver, Renode model/Infrastructure, C2, C3, physical-radio operations, production key provisioning, mesh and multi-hop.

## 2026-12-29 PRE12.2.6 MAC 实验

状态 PARTIAL / BLOCKED。隔离实验修正 CCA 请求拒绝分类，验证有界恢复，并定位重组缓存和 RX 描述符不足的级联影响。双节点 6/8、7/8、8/8 各 180/180 通过。多节点混合负载仍有缺失，6/8 无 pacing 为 0/30 全交付，8/8 为 29/30，6/8 加 pacing 为 27/30。候选未启用生产默认。真实双板 RF 和功耗为 BLOCKED_EXTERNAL_DEPENDENCY，产品时延和公平性目标待确认。PR #141 保持 Draft / OPEN，未合并，PRE10 未启动。详见 engineering/reports/product-mvp/wp3-c1-b/pre12-2-6/。
