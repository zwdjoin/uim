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
| Host regression | PASS, 72/72 CTest | `evidence/owner-dispatch/host-ctest.log` |
| nRF52840 clean configure/build/link | PASS, Zephyr v3.7.0 / SDK 0.17.4 | `evidence/owner-dispatch/nrf52840-clean-build.log` |
| Renode dispatch + existing lifecycle test | PASS, 3/3 independent runs | `evidence/owner-dispatch/renode-repeat-{1,2,3}.xml` |
| Owner-only callback | PASS: test callback checked `k_current_get()` against owner identity on every dispatch | Renode UART assertions in the XML evidence |
| Wake and generation check | PASS: current generation wake accepted; stale generation rejected and counted | Renode UART assertions in the XML evidence |
| Bounded callback contract | PASS: budget 3 observed by the callback; budget violation is rejected by Runtime | Renode UART assertions in the XML evidence |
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
  --results-dir /tmp/uim-wp3-c1-a-dispatch-certified-N \
  --variable RENODE_ROOT:/workspace/renode-wp3-a1 \
  --variable UIM_ZEPHYR_ELF:/tmp/uim-wp3-c1-a-dispatch/zephyr/zephyr.elf \
  /workspace/uim-wp3-c1-a/tests/platforms/zephyr/wp3_b4_lifecycle.robot
```

The `XDG_CONFIG_HOME` is isolated because Renode rejected the shared config directory's lock state on the first invocation; no shared Renode configuration was changed. The clean image reported FLASH 137,916 B and RAM 31,488 B. This is the current Core-only image, not a network-enabled resource result. ELF SHA-256: `84b63764e068e6f4ea4fda6d33ad4ba2fd077d130301f20aff26c96b96cc021e`; HEX: `6fe622f7fe89a5d3ccb6cc5244b7ff129deba5ae8d3213817fa9bd3139cefcb4`; map: `aec8aa702d070bfff8624f6c84d187aaaa53b5d1fe08d1ca06b7594600c7742d`.

## Status boundary

This slice verifies Runtime owner dispatch/wake and lifecycle behavior in Renode. It does not yet implement or verify UDP, Core Messaging delivery, MAC ACK, 6LoWPAN over-the-air, wireless peers, or a network-enabled target resource budget. It is not final C1-A acceptance. PR/independent Review/CI integration evidence is to be added after the exact PR Head is available.

Evidence file SHA-256 values:

```text
72ea0d13b2bef78ab9430229d5242c4f1d7a6a6124a809d1a88a3d45f725dc9e  host-ctest.log
4a422476f7d1c746e32f09b53e9866295bc8169472d2958ac58fc5c6895ea987  nrf52840-clean-build.log
d75d50568c8cc27fc9553a08312bf2d1ca72943a62ca9641f9a7395c387d50cd  renode-repeat-1.xml
21b1c034b7e0eb0b5f8a425760a8d3a4ad1bcb78362300353e44d27818fe6bdb  renode-repeat-2.xml
decef2c567015292b75f338d2995526164c27f5ec405f57a2e1239e3e9c7e9bd  renode-repeat-3.xml
```
