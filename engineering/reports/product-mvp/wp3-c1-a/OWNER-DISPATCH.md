# WP3-C1-A.1 Owner Transport Dispatch/Wake

## Scope and authority

- Approved scope: UIM Issue #124 and its maintainer authorization comment dated 2026-12-24. This report covers the first C1-A product slice only; UDP Adapter work remains separate.
- Local execution: bounded local exception approved by the maintainer in this session because the locked MAEF 0.5.2 host is not configured and no Runner/Lease/Fencing evidence is available. No MAEF execution credentials or Progress revision were fabricated or changed.
- Baseline: UIM `main` `f7c0473f28363c5002e8f7f5bf1a96eb798a05cb`; Zephyr v3.7.0 source `36940db938a8f4a1e919496793ed439850a221c2`; Zephyr SDK 0.17.4, ARM GCC 12.2.0; Renode v1.17.1.
- Write scope: `platforms/zephyr/**`, the existing Zephyr lifecycle test, and this engineering report/evidence only. No Core source, Core public API/ABI, wire format, formal REQ/TC/DAG/Gate/M0/M1, Nordic driver, or Renode model changed.

## Contract implemented

`uim_zephyr_runtime_config_t` now accepts a bounded `transport_service` callback and optional work budget. The Runtime invokes it only on the Core owner thread after Core Poll. The callback returns the count of items it accepted/consumed and must not exceed the budget or block. If it reports work, the owner immediately iterates and polls Core again, so an inbound `message_deliver_at` accepted after the prior Poll is not left asleep until an unrelated deadline. A callback that reports more work than its budget ends the Runtime with an invalid-argument status.

`uim_zephyr_runtime_wake(generation)` is a thread/ISR-safe coalesced notification for a bounded queue that an adapter already owns. It does not carry data and does not call Core. Generation, owner state, and stop gating are protected by a Zephyr spinlock; semaphore give is performed under that gate so a late wake cannot leak across a subsequent Runtime generation. Stale generation attempts return `-EINVAL` and increment a separate counter; an inactive/stopping owner returns `-ESHUTDOWN`. Stop and join remain the completion boundary: a wake can only start an owner iteration while the generation is active, and no dispatch occurs after join.

The configured dispatch budget is capped by `CONFIG_UIM_ZEPHYR_TRANSPORT_WORK_BUDGET` (default 8, range 1–32). Runtime work and transport work use separate budgets.

## Verification

| Check | Result | Evidence |
|---|---|---|
| Host regression | PASS, 72/72 CTest | `evidence/owner-dispatch/host-ctest-review.log` |
| nRF52840 clean configure/build/link | PASS, Zephyr v3.7.0 / SDK 0.17.4 | `evidence/owner-dispatch/nrf52840-clean-build-review.log` |
| Renode dispatch + existing lifecycle test | PASS, 3/3 independent runs on final review-fix ELF; each firmware run covers one baseline lifecycle generation plus three dispatch generations | `evidence/owner-dispatch/review-repeat-{1,2,3}.xml` |
| Owner-only callback | PASS: test callback checked `k_current_get()` against owner identity on every dispatch | Renode UART assertions in the XML evidence |
| Wake and generation check | PASS: current generation wake accepted, stale generation rejected and counted; two Zephyr producer threads concurrently enqueue and wake | Renode UART assertions in the XML evidence |
| Bounded callback contract | PASS: 8-slot queue prefilled with 10 records yields exactly 2 explicit full rejects; service budget 3 drains 16 accepted records including concurrent producers; all accepted records processed | Renode UART assertions in the XML evidence |
| Re-Poll after delivery | PASS: each nonzero transport callback increments an immediate-iteration counter, and the Runtime increments a separate follow-up counter only after the next successful `uim_core_runtime_poll`; the sample waits for and asserts equality before stop | Renode UART assertions in the XML evidence |
| Post-shutdown dispatch | PASS: dispatch counter remained unchanged after join | Renode firmware assertion |

Clean build command:

```sh
source /workspace/wp3a1-zephyrproject/zephyr/zephyr-env.sh
PATH=/workspace/.tooling/cmake-venv/bin:/workspace/.tooling/dotnet:/workspace/.tooling/west-venv/bin:$PATH \
DOTNET_ROOT=/workspace/.tooling/dotnet \
ZEPHYR_SDK_INSTALL_DIR=/workspace/.tooling/zephyr-sdk \
west build -b nrf52840dk/nrf52840 platforms/zephyr/samples/core_boot \
  -d /tmp/uim-wp3-c1-a-dispatch --pristine always -- \
  -DUIM_ROOT=/workspace/uim-wp3-c1-a
```

Renode command (repeated with result directories 1–3):

```sh
XDG_CONFIG_HOME=/workspace/wp3a32-xdg \
PATH=/workspace/.venv-wp3a3-robot/bin:/workspace/.tooling/dotnet:/workspace/.tooling/west-venv/bin:$PATH \
DOTNET_ROOT=/workspace/.tooling/dotnet \
/workspace/renode-wp3-a1/renode-test --skip-building \
  --results-dir /tmp/uim-wp3-c1-a-dispatch-final-N \
  --variable RENODE_ROOT:/workspace/renode-wp3-a1 \
  --variable UIM_ZEPHYR_ELF:/tmp/uim-wp3-c1-a-dispatch/zephyr/zephyr.elf \
  /workspace/uim-wp3-c1-a/tests/platforms/zephyr/wp3_b4_lifecycle.robot
```

The `XDG_CONFIG_HOME` is isolated because Renode rejected the shared config directory's lock state on the first invocation; no shared Renode configuration was changed. The clean test image reported FLASH 138,920 B and RAM 34,080 B, including the test queue and two producer stacks. It does not enable the UDP network stack and is not a network-enabled resource result. Final review-fix ELF SHA-256: `aaeaed759c6667bee5f7e91111687248b5a6370bda399ed478917b62ddeed32c`; HEX: `c4aadf41cfe26c1b80856de38d3a0236935eecc834c6357eee8ca803e7ad027a`; map: `df8892c47e1d635ec7272fca470336ceca6eff337577e0f852d4dcbeb9df44f1`.

## Diagnostics and corrections

Initial evidence attempts and failures are preserved in `evidence/owner-dispatch/diagnostics/`. The first Renode invocation failed before emulation because the shared user config lock was invalid; using the existing isolated `XDG_CONFIG_HOME` resolved the environment issue. An early test callback returning zero never entered the immediate re-Poll path; the fixture now queues bounded work and asserts both the immediate iteration and the subsequent successful Core Poll before stop. A later test shutdown happened before the legacy Core immediate-work assertion; the sample keeps the original B4 lifecycle generation separate and runs the transport fixture in three subsequent generations. Finally, Robot wait order was corrected so earlier lifecycle UART markers are consumed before later dispatch markers. No failures were suppressed; current-Head validation is rerun after this review fix.

## Status boundary

This slice verifies Runtime owner dispatch/wake and lifecycle behavior in Renode. It does not yet implement or verify UDP, Core Messaging delivery, MAC ACK, 6LoWPAN over-the-air, wireless peers, or a network-enabled target resource budget. It is not final C1-A acceptance. PR/independent Review/CI integration evidence is to be added after the exact PR Head is available.

Evidence file SHA-256 values:

```text
Final review-fix test artifact hashes are listed in `evidence/owner-dispatch/SHA256SUMS`.
```
