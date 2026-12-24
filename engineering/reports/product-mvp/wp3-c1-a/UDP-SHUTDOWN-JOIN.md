# WP3-C1-A UDP Shutdown/Join Repair Evidence

## Scope and status

This report records the local implementation and validation of the UDP Runtime shutdown/join repair in the existing WP3-C1-A worktree. Baseline is PR #125 merge `00cba6513dac36968347c9e3bfbb7a8731bb5bb3`. The work remains within Issue #124: Zephyr platform adapter, sample, and lifecycle-test paths only. No `core/**`, `include/uim/**`, wire format, Nordic driver, Renode model, or formal REQ/TC/DAG/Gate/M0/M1 state changed.

Product source is not yet committed or pushed. The local independent source review passed against the baseline plus the working-tree diff. GitHub PR CI and formal GitHub review have not run; the feature remains PARTIAL pending exact-Head CI, PR review, and normal integration.

## Root cause

The UDP RX worker stack in the sample was 3072 bytes. Zephyr socket send processing consumed most of that stack and corrupted the receive thread's execution state. In the diagnostic build with stack initialization enabled, stack-space evidence showed 1928 bytes unused before `zsock_sendto()` and 844 bytes after it. The failure snapshot captured a Zephyr UsageFault (`reason=35`) with the UDP receive thread as the current thread and a corrupted stack/backtrace. The Owner was ready, so the observed Join stall was a consequence of the RX thread fault, not proof that Owner Stop itself had failed.

A 4096-byte diagnostic run let the Owner finish cleanup and Join and let the peer receive the datagram, but only 104 bytes remained in the RX stack after the socket send. This was not an acceptable margin. The configured sample stack is now 6144 bytes. The earlier change that performs semaphore give after releasing the Owner spinlock is retained: a semaphore give may immediately reschedule the higher-priority Owner, which must acquire that gate during exit. It prevents a lock handoff hazard but was not the primary cause of the original 3072-byte failure.

## Shutdown ordering

The exercised path is:

```text
request_stop sets stop flag
  -> wake semaphore is given after releasing owner gate
  -> Owner exits poll/dispatch loop
  -> Owner cleanup quiesces Runtime and closes/destroys Core when safe
  -> stopped callback runs
  -> Owner state becomes completed
  -> owner_done semaphore is given
  -> join consumes completion and joins the actual Owner thread
  -> caller stops/joins UDP peer and closes/joins UDP RX worker
```

The UDP adapter close path clears the bound generation, requests receiver stop, joins the receiver with a finite timeout, then closes the socket and releases the singleton stack guard. A timeout leaves socket/stack ownership intact so close can be retried. UDP receive and transmit queues are static and bounded; full queues increment explicit counters.

## Implemented changes

- Added a Zephyr UDP adapter with bounded RX/TX queues, UDP send/receive, generation-gated wake, owner-only Core `message_deliver_at` and outbound message handling, and finite RX-thread join on close.
- Added a Runtime `prepare` callback invoked by the Owner after Runtime open and before Core start, so existing Core messaging configuration occurs on the Owner without changing Core public API/ABI.
- Moved Owner wake semaphore give outside the spinlock-protected gate in wake/stop paths.
- Raised the sample UDP RX stack setting from 3072 to 6144 bytes and widened its Kconfig range.
- Added a peer thread with a second real Core Runtime. It validates the request using Core messaging, creates the response with Core messaging, and sends the Core-produced frame back over UDP. The Owner receives and validates the response through the adapter.
- Fixed sample stats collection to occur after UDP adapter close has joined the receive worker, preventing an observation race.

## Verification

| Check | Result | Evidence |
|---|---|---|
| Zephyr clean configure/build/link | PASS | nRF52840 DK, Zephyr 3.7.0, Zephyr SDK 0.17.4, ARM GCC 12.2.0; output `/tmp/uim-wp3-c1-a-final-build.log` |
| Final ELF / HEX | PASS | ELF SHA-256 `fe3b62d1486002c425e911e51dcba082560bb99bf67891b4f876ea8ea2cc2352`; HEX SHA-256 `5a3facb619cbdd9855d2552629ea82241a0bad30f0d47af7853be898b0fc5d15` |
| Linked image size | PASS | Flash 205,116 B; static RAM 104,544 B from the final linker output. Runtime peak RAM is not measured by linker size. |
| Host regression | PASS, 72/72 CTest | `/tmp/uim-wp3-c1-a-host-ctest.log` |
| Renode end-to-end, final ELF | PASS, 1/1 | `/tmp/uim-wp3-c1-a-final-e2e/robot_output.xml`; firmware marker verifies `tx=1 peer_rx=1 peer_tx=1 rx=1 delivered=1 core_rx=1` |
| Renode repeat | PASS, 100/100 | `/tmp/uim-wp3-c1-a-repeat100.log`, with per-iteration XML under `/tmp/uim-wp3-c1-a-repeat100/iteration{1..100}/` |
| Lifecycle/dispatch counts in each firmware run | PASS | Four sequential Runtime generations: one without Transport Dispatch and three with Dispatch; each run checks cleanup and join. Thus the 100-run repeat covers 100 basic Owner lifecycles, 300 Dispatch-enabled lifecycles, and 100 complete bidirectional UDP/Core exchanges. |
| Source diff whitespace check | PASS | `git diff --check` |
| Independent local source review | PASS | Reviewer checked the local diff against baseline `00cba6513dac36968347c9e3bfbb7a8731bb5bb3`; no blocking issue. This is not GitHub formal approval. |
| Exact PR Head CI / formal Review | NOT RUN | No PR for this local diff yet. |

The Robot test asserts final Core frame contents, peer Core processing, local Core reply receipt, UDP send/receive counters, owner dispatch, queue bounds, cleanup, and Join. UDP send success is not used as a substitute for peer or local Core receipt.

## Resource and evidence boundary

- Sample thread stack allocations: Main 4096 B, Owner 8192 B, UDP RX 6144 B, UDP peer 8192 B, and two transport producer threads 1024 B each. These are configured stack sizes, not observed high-water values.
- UDP receive and transmit queue capacity: 4 frames each; each queue stores a bounded `UIM_CORE_MESSAGE_MAX_FRAME_V1` frame plus metadata.
- Final linked static RAM: 104,544 B. Runtime peak RAM / actual per-thread stack high-water in the final non-diagnostic image: UNKNOWN.
- Static Flash: 205,116 B of 1 MiB.
- Renode is software simulation only; no physical nRF52840, RF, power, MAC ACK, 6LoWPAN, or multi-hop claim is made.

## Review and integration boundary

The independent review is tied to the source worktree as it existed before this report was added. The report itself is a factual record of the captured commands and outputs. Before PR integration, rerun the required build and tests on the final commit, obtain independent review bound to the exact PR Head, and verify all required PR CI for that Head. Until then WP3-C1-A remains PARTIAL.

## Post-merge update (2026-12-24)

- PR #126 Head `d3b175f331452a814ca6647a470be7d871040a54` was merged normally with merge SHA `5d60bf87f715bb4942876913bc40a4e9687d134e`; the merge SHA is current `origin/main` and contains the reviewed Head.
- All required PR Head checks passed. Bootstrap macOS was skipped and is not counted as passed. Main push workflows for the merge SHA all succeeded: Bootstrap structural checks `51517437207` (macOS skipped), Studio UI `51517437217`, WP3-B Zephyr Core-only `51517437238`, and Studio `51517437295`.
- Independent technical review PASS was recorded against exact PR Head in [comment 8021803141](https://github.com/zwdjoin/uim/pull/126#issuecomment-8021803141). No GitHub formal review account approval was recorded; the independent review is distinct from that status.
- WP3-C1-A remains **PARTIAL** because separate controlled failure injection for UDP send-failure shutdown and the race between socket close and an active RX callback has not been run. The #124 product PR allowance is 2/2 (#125 and #126); further product-path testing requires new maintainer authorization. No C1-B/C2/C3 work is authorized by this closeout.
