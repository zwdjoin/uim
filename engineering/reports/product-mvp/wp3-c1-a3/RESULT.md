# WP3-C1-A.3 Resource Measurement and Budget Check

Software measurement status: **COMPLETE**. The approved software-only scope is complete, including exact RX/TX fixed data-pool historical high-water accounting. Real nRF52840 board RAM, Stack, and network-buffer measurements are **DEFERRED** because no physical development board is available. Total runtime RAM high-water remains **UNKNOWN** and is not a blocker for this software-stage result.

## Scope and implementation

This work adds test-only resource instrumentation and a repeatable build-report script. It does not change Core headers/API/ABI, Wire Format, the production UDP adapter, or network behavior. `wp3_c1_a3_resource.conf` enables Zephyr slab maximum-utilization tracking only for the resource test image. The test image runs the existing lifecycle suite and five 0/456/1024/1024/1024-byte Core payload round trips across two configured IPv6 peer endpoints. Product/default configuration retains one peer. No wireless, 6LoWPAN, or physical-radio claim is made.

## Baseline and reproducibility

- UIM base: `170b2cdadb6e29762e44ab1e334080e9767797a6` (PR #132 merge and main at start).
- Zephyr: v3.7.0, source SHA `36940db938a8f4a1e919496793ed439850a221c2`.
- Board: `nrf52840dk/nrf52840`.
- Zephyr SDK 0.17.4; `arm-zephyr-eabi-gcc` 12.2.0; west 1.3.0; CMake 3.31.6.
- Renode v1.17.1 source SHA `e91f8232b77f0b73d8f0804da6d2b231be4af046`; final exact-data-pool measurement firmware ELF SHA-256 `f557392109f0e7f3b985f6868b9f9db8669b4870374c4ad5051e4a525bfb96ac` (manifest and individual run checksums in `evidence/`).
- The product image and measurement image are separate clean build directories. The final measurement image build is `/tmp/uim-c1-a3-livepeak-verified`; it enables only test hooks and measurement Kconfig. Commands, full build output, `.config`, link map, test output, and SHA-256 entries are included under `evidence/`.
- MAEF project lock remains v0.5.2 (`host_status=NOT_CONFIGURED`, `profile=project-sidecar`). `maef --version` was attempted and the CLI is not installed; formal Runner/Lease/Fencing are not validated. No MAEF config or project authorization state was changed.

Reproduction commands (from the repository root; tool paths are from the pinned environment above):

```sh
west build -p always -b nrf52840dk/nrf52840 platforms/zephyr/samples/core_boot \
  -d /tmp/uim-c1-a3-product-final -- \
  -DCONF_FILE=/workspace/uim-wp3-c1-a2/platforms/zephyr/samples/core_boot/prj.conf
tests/platforms/zephyr/wp3_c1_a3_apply_pool_peak_patch.sh /workspace/wp3a1-zephyrproject/zephyr
west build -p always -b nrf52840dk/nrf52840 platforms/zephyr/samples/core_boot \
  -d /tmp/uim-c1-a3-livepeak-verified -- \
  -DCONF_FILE=/workspace/uim-wp3-c1-a2/platforms/zephyr/samples/core_boot/prj.conf \
  -DOVERLAY_CONFIG='/workspace/uim-wp3-c1-a2/tests/platforms/zephyr/wp3_c1_a1.conf;/workspace/uim-wp3-c1-a2/tests/platforms/zephyr/wp3_c1_a3_resource.conf' \
  -DUIM_WP3_C1_A1_TEST_HOOKS=ON
ctest --test-dir /tmp/uim-c1-a3-host --output-on-failure
```

The final test-image relink log is retained separately because the final thread-summary instrumentation was added after the clean test configuration build. The exact Robot command and environment are recorded in `evidence/RUN-MANIFEST.json` and the run artifacts.

## Resource accounting method

The linker's RAM-region usage is the non-overlapping static reservation: `.data`, `.bss`, `.noinit`, static thread stacks, Core pools, adapter objects, Zephyr packet slabs, and network buffer storage. Those components must not be added again to the linker total. `CONFIG_HEAP_MEM_POOL_SIZE=0`; the Core allocator and packet/data pools are statically backed. Runtime allocation requests from the disabled global heap do not provide a separate positive heap peak.

ThreadAnalyzer measures stack high-water using Zephyr stack initialization/usage data. Owner and UDP RX stacks are sampled after the real lifecycle workload; the network traffic-class RX thread and two test peer threads are sampled after the 1080-byte exchanges. `CONFIG_NET_TC_RX_COUNT=1` produces `rx_q[0]`; `CONFIG_NET_TC_TX_COUNT=0` means there is no network TX traffic-class thread in this configuration. ISR stack high-water is emitted by Zephyr's analyzer.

`k_mem_slab_runtime_stats_get` provides exact current and historical maximum allocated bytes for Zephyr RX/TX packet slabs because the measurement overlay enables `CONFIG_MEM_SLAB_TRACE_MAX_UTILIZATION`. Zephyr `NET_BUF_POOL_USAGE` exposes current availability/capacity. For exact historical RX/TX data-pool entry peaks, the measurement build applies `wp3_c1_a3_pool_peak.patch` to pinned Zephyr v3.7.0. A test-only atomic live-entry counter increments when a pool entry is checked out and decrements in `net_buf_destroy()` before the entry returns to the freelist; the maximum is updated from the live count. Allocation failures also pass through destroy and balance the counter. This does not derive peak from `avail_count`, so it avoids the early-availability update race. An independent review caught that an earlier draft put `atomic_dec()` inside `__ASSERT_NO_MSG`; with assertions disabled Zephyr compiled away the side effect. The decrement is now a standalone statement and the allocation/unref smoke check returns to zero. The count is exact for `rx_bufs` / `tx_bufs` fixed-pool entries; each configured entry reserves one fixed 128-B fragment. The patch is test-only and does not alter product network behavior. Three final Renode runs on the same ELF assert the exact shutdown line. The product ELF is measured separately.

## Measurements

| Metric | Result | Environment / method | Status |
|---|---:|---|---|
| Product Flash | 208,212 B / 1 MiB | clean Zephyr product link, `west build` | PASS |
| Product static RAM | 138,720 B / 256 KiB | clean Zephyr product link; includes static pools/stacks | PASS |
| Test-hook Flash | 216,520 B / 1 MiB | final clean Zephyr measurement image with test hooks and exact pool live counter | PASS |
| Test-hook static RAM | 150,368 B / 256 KiB | measurement image; includes extra test peer and instrumentation | PASS |
| Total runtime RAM high-water | UNKNOWN | Renode does not provide a trustworthy whole-system live-RAM high-water across all kernel/network allocation domains | UNKNOWN |
| Real nRF52840 total runtime RAM | — | Physical development board unavailable; no hardware observation | DEFERRED |
| Real nRF52840 Owner/UDP/network Stack high-water | — | Physical development board unavailable; Renode stacks are software-emulator observations only | DEFERRED |
| Real nRF52840 network Buffer high-water | — | Physical development board unavailable; Renode fixed-pool peaks are software-emulator observations only | DEFERRED |
| Global heap peak | 0 B capacity | `CONFIG_HEAP_MEM_POOL_SIZE=0`; no global heap arena | PASS (not a measured positive heap) |
| Owner stack | 8,192 B configured / 5,368 B high-water / 2,824 B free | Owner callback stack-space measurement | PASS in Renode |
| UDP RX stack | 6,144 B configured / 4,032 B high-water / 2,112 B free | ThreadAnalyzer after traffic | PASS in Renode |
| Network RX thread | 1,536 B configured / 352 B high-water / 1,184 B free | `rx_q[0]`, Zephyr ThreadAnalyzer after traffic | PASS in Renode |
| Test peer responder stacks | 8,192 B each / 6,328 B high-water / 1,864 B free each | Two test-only responders; not product threads | PASS in Renode |
| Network TX traffic-class thread | none | `CONFIG_NET_TC_TX_COUNT=0` | N/A |
| ISR stack | 2,048 B configured / 216 B high-water / 1,832 B free | Zephyr ThreadAnalyzer | PASS in Renode |
| RX packet slab | 4 blocks / peak 256 B / shutdown current 0 B | Zephyr slab runtime stats | PASS in Renode |
| TX packet slab | 4 blocks / peak 128 B / shutdown current 0 B | Zephyr slab runtime stats | PASS in Renode |
| RX data pool | 9/16 fragments = 1,152/2,048 B peak; live=0 and 16/16 available after shutdown | Zephyr fixed-pool live-entry high-water hook; three identical Renode runs on ELF `f5573921…` | PASS (Renode software) |
| TX data pool | 16/16 fragments = 2,048/2,048 B peak; live=0 and 16/16 available after shutdown | Zephyr fixed-pool live-entry high-water hook; three identical Renode runs on ELF `f5573921…` | PASS (Renode software) |
| Owner Core pool | 16,384 B cap / 7,488 B peak / 0 B live after shutdown | existing bounded allocator stats | PASS in Renode |
| Peer Core pool | 32,768 B cap / 23,248 B peak / 0 B live after shutdown | real peer Core response path | PASS in Renode |
| RX/TX adapter queue | cap 4/4; observed peak 4/1 frames | test hook queue high-water | PASS in Renode |
| Minimum RAM margin against approved cap | 70,995 B beyond required reserve | 262,144 - 138,720 = 123,424 B static room; reserve requirement 52,429 B | PASS by static upper bound |

The static build is below the approved 209,715-B RAM budget by 70,995 B and leaves 123,424 B of physical RAM unreserved in the link image. Because the global heap is disabled and the relevant pools/stacks are statically included, this is a conservative linked-capacity comparison, not a measured dynamic-runtime peak. The test image also stays below the budget, but its extra test-only memory is not substituted for product configuration.

## Scenario coverage

The existing test image exercises startup; one IPv4 peer; IPv6 traffic using two configured peer endpoints; five round trips including three 1080-B frames; RX/TX activity in the loopback path; adapter/peer shutdown; and the existing send-failure, active-RX-close, timeout/retry, generation-isolation, and repeated lifecycle tests. The owner and Core pool return-to-zero values are checked. Network pool state is printed at boot and after shutdown; exact packet-slab peaks and exact data-pool entry peaks are retained in the final UART evidence.

This does not provide a reliable physical nRF52840 runtime RAM peak or physical network-thread high-water. Renode's stack results are emulator evidence only. A physical-board run should use the same Zephyr config/firmware, ThreadAnalyzer, pool instrumentation, and workload, capture all thread records and allocator counters over the complete scenario, and compare the product build's static reservation plus measured dynamic maxima without double-counting.

## Validation summary

| Check | Result | Evidence |
|---|---|---|
| Host Debug CTest | PASS, 73/73 | `evidence/host-ctest-livepeak-followup.log` |
| nRF52840 product clean build/link | PASS | `evidence/zephyr-product-clean-build.log` |
| nRF52840 measurement image clean build/link | PASS, final live-counter instrumentation; 216,520 B Flash / 150,368 B static RAM | `evidence/zephyr-data-pool-livepeak-verified-clean-build.log` |
| Measurement image final relink | PASS | `evidence/zephyr-test-final-incremental.log` |
| IPv4/IPv6 + two-peer 1080-B Core/UDP loopback | PASS, 3/3 consecutive Robot runs on ELF `f5573921…`; five exchanges/run (three to peer 0, two to peer 1), local Core delivery 5/5, exact data-pool high-water and zero-live shutdown asserted | `evidence/data-pool-livepeak-run{9,10,11}/` UART/Renode logs, XML and SHA-256 manifest |
| Existing lifecycle repeat suite | PASS, existing 30 repeats per failure/close/timeout case in each run | same final Robot outputs |
| Independent review | PASS on PR Head `9748eeea5b34131e695f7d5c8ab71c099722fd33` | PR #133; non-blocking thread-match suggestion addressed |
| Exact Head GitHub CI | PASS (required checks); macOS bootstrap SKIPPED | PR #133 check rollup |
| PR integration | MERGED; merge `ff003a55c6cad63b400026477e550a54f02ec3b4` | PR #133 |
| Merge-commit main Push CI | PASS; macOS bootstrap SKIPPED | run IDs in `evidence/RUN-MANIFEST.json` |

Initial runs failed because the Robot test waited for peer stack lines in fixed order; Zephyr ThreadAnalyzer enumeration is not stable. A first attempt to assert multiple summary fields directly also failed due Robot keyword argument parsing; that raw failure is retained under `evidence/renode-final8/`. The final firmware emits a PASS/FAIL marker for exact thread matches, and Robot asserts the PASS marker. The previous `data-pool-final-run1..3` evidence and the initial incorrect live-counter attempts remain preserved and are not used as final proof. Final runs 9–11 use the same test ELF SHA `f5573921…`; each logs two distinct peer endpoints, five Core frame exchanges, exact thread-role matching, exact RX/TX pool peaks (9 and 16), and shutdown live=0/availability=16/16. Full run and artifact hashes are in `evidence/DATA-POOL-PEAK-EVIDENCE.json`.

## Remaining backlog and boundary

- Real-board nRF52840 RAM, Stack, and network-buffer measurements are DEFERRED until a physical development board is available. Track this in the UIM backlog; it does not block this software-stage completion.
- Total runtime system RAM high-water remains UNKNOWN because Renode does not expose a trustworthy whole-system high-water across all kernel/network allocation domains. Keep it UNKNOWN; do not substitute static link RAM or Renode estimates.
- WP3-C1-A.3 software measurement is COMPLETE. Physical hardware measurements remain an explicit acceptance gap for future board-backed validation; Renode results are software-emulator evidence only.
- No C1-B, C2, C3, Core API/ABI, Wire Format, formal REQ/TC/DAG/Gate/M0/M1, or MAEF configuration changes.

## Integration update (2026-12-24)

PR [#133](https://github.com/zwdjoin/uim/pull/133) was squash-merged from exact Head `9748eeea5b34131e695f7d5c8ab71c099722fd33`; merge SHA `ff003a55c6cad63b400026477e550a54f02ec3b4` is the verified current `main`. Independent read-only review PASS is bound to the PR Head above. All required PR checks and merge-commit main Push checks passed: Bootstrap Ubuntu, Studio, Studio Browser, Zephyr Core-only (nRF52840), MCU crypto, product-batch, Worker ASan/UBSan and Mesh ASan/UBSan. Bootstrap macOS was SKIPPED and is not counted as passed. No new review comments were present at merge time.

This follow-on completes the software-only A.3 resource-measurement scope. Exact RX/TX data-pool peaks were captured with an allocation-time counter on the pinned Zephyr source and repeated three times with identical results. Real nRF52840 RAM, Stack, and network-buffer measurements are DEFERRED because no physical development board is available; add them to the UIM backlog for a future board-backed run. Total runtime RAM peak remains UNKNOWN. These gaps are reported explicitly and are not represented by Renode values. No C1-B/C2/C3 work started and formal REQ/TC/DAG/Gate/M0/M1 states were not changed.


## Software-only follow-up (2026-12-24)

The maintainer approved deferring real-board measurements because no physical nRF52840 development board is available. Accordingly, physical total RAM, stack and network-buffer measurements are **DEFERRED**, remain in the UIM WP3 backlog, and are not prerequisites for completing the A.3 software measurement stage. Renode figures remain labelled as emulator observations. Total system runtime RAM high-water remains **UNKNOWN**.

Exact fixed-pool live-entry high-water is now available. The measurement build applies `tests/platforms/zephyr/wp3_c1_a3_pool_peak.patch` only to Zephyr v3.7.0 source SHA `36940db938a8f4a1e919496793ed439850a221c2`. It increments an independent live counter when an entry is checked out and decrements in `net_buf_destroy()` before freelist return; the maximum is updated atomically from that live count. Each of 16 RX/TX fixed-pool entries reserves one 128-byte data fragment.

The independent review identified that the earlier availability-derived count could undercount because Zephyr increments `avail_count` before freelist return. A later draft placed the live-count decrement inside `__ASSERT_NO_MSG`; the assertion was disabled in this config and therefore removed the decrement side effect. That defect was fixed by making the decrement standalone. The startup allocation/unref probe now reports `before=0 allocated=1 released=0`, and three final Robot runs assert and produced the same history: RX peak 9/16 (1,152 B of 2,048 B), TX peak 16/16 (2,048 B of 2,048 B), with RX/TX live=0 and available 16/16 after shutdown. The final test image ELF SHA-256 is `f557392109f0e7f3b985f6868b9f9db8669b4870374c4ad5051e4a525bfb96ac`; build, test source/patch hashes, failed diagnostic attempts, and raw final run artifacts are indexed in `evidence/DATA-POOL-PEAK-EVIDENCE.json`.

A.3 software resource measurement is **COMPLETE** with the hardware gap explicitly retained. This does not change broader WP3-C1-A status, authorize C1-B/C2/C3, or change formal REQ/TC/DAG/Gate/M0/M1 states.
