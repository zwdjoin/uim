# PRE12 证据索引

## Git/授权与工作区

- GitHub main：`f18458174fe6a67eb1971c1abcc0fe604eb14b92`。运行 `git fetch origin main` 后本地 `origin/main` 到达此 SHA；此前本地 ref 落后四个提交。
- 调查 worktree：`/Users/zwd/work/codex/projects/uim/.worktrees/pre12-investigation`，分支 `investigation/wp3-c1-b-pre12-joint-root-cause`，基线精确为 f184581。原 UIM 根工作树分支 `recovery/local-mac-environment` 有未提交 HANDOVER/PROJECT_STATUS 修改和未跟踪 worktrees；没有覆盖或改写。PRE11 worktree 保持其原状。
- PR #139：MERGED；PR head `4383ee7fe01fa90ad3aab007d2d62f300800383e`，merge `146ca52b8d0cc0b6c059546bcfda9061988604ae`，main 含该 merge。
- Issue #137 仍 OPEN；其既有授权评论只覆盖 C1B-PRE4 工作，不包含 PRE12。本轮允许范围来自当前用户指令：源码/日志只读分析、判别实验计划与报告。未修改产品通信源码、未创建修复 PR、未合并。
- UIM `main` 与原 PRE11 branch 在 `tests/platforms/zephyr/c1b_diagnostics/` 文件无差异；当前 main 中的调查依据与已合入 PRE11 诊断源码一致。

## PRE11 固件、配置与哈希

Zephyr source checkout：`/Users/zwd/work/codex/platform/dev-tools/uim-recovery-20261226/zephyr-local/zephyr`，`36940db938a8f4a1e919496793ed439850a221c2`，worktree clean。Nordic HAL：`.../zephyr-local/modules/hal/nordic`，`ab5cb2e2faeb1edfad7a25286dcb513929ae55da`，worktree clean。完整 ELF size/SHA、角色与 CMakeCache 指纹见 PRE11 `EVIDENCE_INDEX.md` 与 `BUILD_ARTIFACTS.sha256`。

| 节点/帧/trace | ELF SHA-256 | 字节 |
|---|---|---:|
| A / 56 B / ON | `70f93c2e2a125433b5ff526d67cdbf621f8f63431f5530e467fa20268ad1ee12` | 3,638,608 |
| B / 56 B / ON | `3958dafc840cfaac4315ec21ab8a34e832e1cc0ac3b46f99e4778b47b50dae76` | 3,638,380 |
| A / 512 B / ON | `3dae204ec8790993bc3351addafc9b563ad502c9d6ad7e81df9f0181758e40b5` | 3,638,856 |
| B / 512 B / ON | `c7d58a2b859efea181cd6e560e8fc6529e6ad9f3a2b35a37b7cdd4d339a10f89` | 3,638,636 |
| A / 1080 B / ON | `2cd6f634145bfab60bf5d76374ed9c2d3d850f2de1065c8f398f30bedb980cfe` | 3,638,912 |
| B / 1080 B / ON | `db16a2705dce4053fadab74ca54812969f6f5497e94a5485744a7dd280c7ab44` | 3,638,692 |
| A / 56 B / OFF | `647d3d9914dc0ec5d07cbf24f64f1404d06bfbbab85fbf6adacb385d01af5553` | 3,582,976 |
| B / 56 B / OFF | `900821c5863f55f7e184199da11dce3c0557897a49dfa77389abb8b852786aa1` | 3,582,764 |

- Common `wireless/prj.conf` SHA-256: `efba0783dbe8cc8756a3df6f673ef435f5c94d85a593448163a3e184d452a62f`; generated `.config` SHA-256: `6e7e79212ce8418f6cd62e9e0b5a98621a30933b5b334367bffec398251487e7` (all eight builds). Config includes `NET_CONFIG_IEEE802154_ACK_REQUIRED=y`, 6LoWPAN and IEEE802.15.4 fragmentation, CSMA-CA enabled, ALOHA disabled, `RADIO_TX_RETRIES=3`, PAN `0xCAFE`, channel 26. Actual outgoing data FCF also confirms ACK-request bit set.
- The eight ELF hashes were rechecked in the existing PRE11 worktree using `sha256sum -c engineering/reports/product-mvp/wp3-c1-b/pre11/BUILD_ARTIFACTS.sha256` (exit 0, 8/8). Repository `SHA256SUMS` was checked in this clean f184 worktree (exit 0). No builds or dependencies were run/downloaded during PRE12.

## 原始运行证据

All raw A/B UARTs remain in `engineering/reports/product-mvp/wp3-c1-b/pre11/evidence/`:

- Trace-on 56/512/1080 B: `pre11-{56,512,1080}-{repeat1,repeat2,final3}-{A,B}.uart.log` (18 node logs).
- Trace-off control: `pre11-56-{A,B}-off-final3.uart.log`.
- Per-run normalized records and validators: `pre11-{56,512,1080}-{repeat1,repeat2,final3}.jsonl` and `*-verify.json`.
- Each of the 9 trace-on validators says `observed_trace_complete=true`; Ring dropped counters are zero. Each 512/1080 run has one `FRAG1_TX` parsed from actual recorded MAC bytes and one peer `FRAG1_RX`; no `FRAGN_TX/RX` or reassembly-complete event. Each trace-on data ACK chain fails. 56 B Core/UDP bidirectional application delivery passes while ACK chains fail.
- For 512/1080 final3, `FRAG1` is size 560/1128, tag 1, offset 0, 109 bytes carried; outgoing MAC frame is 118 bytes, FCF `0x9861`, destination short address 0002. ACK bytes `02 00 92` / `02 00 bd` match DSN 146 / 189. For 56 final3, DSN 132 / 213 ACK bytes are `02 00 84` / `02 00 d5`; both arms reject.
- Cycles are local to each target and are not a synchronized A/B clock. Use frame, DSN, direction and datagram ID for cross-node association.
- Existing `TRACE_VALIDATION.md`, `MAC_ACK_DIAGNOSTICS.md`, `SIXLOWPAN_FRAGMENT_DIAGNOSTICS.md` and `INSTRUMENTATION_IMPACT.md` describe ring capacities, test interpretation and trace timing caveats. Trace-off only logs `done=1`; it does not report ACK outcome.

## 源码位置

Zephyr v3.7.0, exact checkout above:

- `subsys/net/l2/ieee802154/ieee802154_6lo.c:38-60`: IPv6 compression and fragmentation context.
- `subsys/net/l2/ieee802154/ieee802154_6lo_fragment.c:95-119,180-211`: FRAG1/FRAGN header creation and one-fragment-per-call behavior.
- `subsys/net/l2/ieee802154/ieee802154.c:177-248,473-581`: synchronous radio send, ACK wait/error propagation, per-fragment loop and early return.
- `drivers/ieee802154/ieee802154_nrf5.c:580-663,1147-1186`: TX wait/callback, HAL error mapping (`NO_ACK` to `-ENOMSG`).

Nordic HAL v3.7 manifest-locked checkout above:

- `driver/src/nrf_802154_core.c:1985-2065`: receive filter, ACK request/autocack gate, ACK generation, TX_ACK state and received-frame notification after arm failure.
- `driver/src/nrf_802154_trx.c:139-140,1624-1778`: `TXRU_TIME=40`, `EVENT_LAT=23`, ACK arming, PPI/TXREADY check and late-path cleanup.
- `common/include/nrf_802154_const.h:174-176`: `TURNAROUND_TIME=192`, `ACK_IFS`.
- `common/include/nrf_802154_types.h:84-90`: result 5 is `NRF_802154_TX_ERROR_NO_ACK`.
- `tests/platforms/zephyr/c1b_diagnostics/radio_probe/src/radio_trace.c:1-56,60-90`: PRE11 linker wrappers, including spinlock/register read immediately around ACK arm and start/completion hooks.
- `tests/platforms/zephyr/c1b_diagnostics/wireless/src/frag_trace.c:19-56`: test hook wraps receive-side `ieee802154_6lo_reassemble`, not outbound fragment constructor.

## Renode evidence limitation

- Renode Host repository HEAD `cfd6808b2a242d72e7adde457aaf6332ce9190ef`; checked-out Infrastructure source `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`.
- Host HEAD's gitlink for `src/Infrastructure` is `43995ff3c32267466c893e41aabc492bfed0600b`; the local Renode Host checkout reports the submodule modified to `cea1dc0`. The RADIO source file has different GitHub blob IDs at the two Infrastructure revisions. The saved runner log records Robot execution/PID but not a binary hash. Thus the exact compiled Host/Infrastructure executable pair is not independently pinned by the raw log; keep the Renode source/runtime binding as a provenance limitation.
- Checked-out `NRF52840_Radio.cs` in Infrastructure `cea1dc0` models instant READY/TXREADY ramp (no physical ramp) and packet-presence CCA, not analog energy/threshold semantics. ACK generation is software Nordic HAL behavior, not a model-side automatic ACK feature. These facts make PPI/TIMER timing mismatch plausible but do not prove Renode is the failure cause.
- Renode Infrastructure PR #3 is OPEN at head `63fd8bfafbb1fdaba33d0b1d4086ccd246b44fc4`, base `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`. No source/model modification was made.

## 核验命令与结果

- `git fetch origin main` — updated local tracking ref from `7d4e060...` to `f184581...`.
- `git worktree add -b investigation/wp3-c1-b-pre12-joint-root-cause .worktrees/pre12-investigation origin/main` — new isolated report worktree at exact main; existing root/other worktrees left intact.
- `sha256sum -c engineering/reports/product-mvp/wp3-c1-b/pre11/SHA256SUMS` — exit 0.
- In existing PRE11 worktree: `sha256sum -c engineering/reports/product-mvp/wp3-c1-b/pre11/BUILD_ARTIFACTS.sha256` — exit 0, 8/8.
- PRE11 evidence and generated trace JSON were inspected read-only. No new Renode, board, build or product tests ran; findings above are analysis of existing logs/source only.
