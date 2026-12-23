# WP3-B.3 Acceptance Evidence — Zephyr Runtime, Clock and Provider Wake

## Scope and baseline

- Work package: WP3-B.3, approved by UIM Issue #113.
- UIM base: `6e0890e25a6c8a51d670506abd2a672b6655a7b1` (WP3-B.2 merge).
- Zephyr v3.7.0, source revision `36940db938a8f4a1e919496793ed439850a221c2`.
- Board: `nrf52840dk/nrf52840`; Zephyr SDK 0.17.4, GCC 12.2.0.
- Renode 1.17.1; nRF52840 platform from the pinned WP3-A infrastructure test checkout.

## Implementation

- Added a singleton owner-thread adapter. Core create/init/runtime-open/start, Provider request/cancel/response, Poll, quiesce/stop/close/destroy run on that owner thread.
- External completion and stop requests use Zephyr atomics and bounded queue/semaphore operations. Completion queue saturation returns `-ENOSPC`; old runtime generations are counted and ignored.
- The clock extends Zephyr's 32-bit millisecond uptime across wrap, resets on a new runtime epoch, and rejects a small backward regression.
- An initial Poll establishes the Core Runtime time domain before the `started` callback can arm periodic sources. Poll then uses the Core's next wake deadline and waits on a semaphore with a bounded immediate-work retry. Provider operations have a bounded deadline table. Completion arrival tick is captured at enqueue; a reply queued after its deadline is marked `OUTCOME_UNKNOWN` before the reply can resolve it.
- A failed Core Runtime close does not destroy Core or release its backing allocations. No `include/uim/**`, Core source, public Core API/ABI, or Core runtime behavior changed.

## Verification

### Host Core and platform helpers — PASS

```sh
/workspace/.tooling/cmake-venv/bin/cmake --build /tmp/uim-wp3-b3-host --parallel 2
/workspace/.tooling/cmake-venv/bin/ctest --test-dir /tmp/uim-wp3-b3-host --output-on-failure
```

Result: 37/37 pass, including bounded pool and clock wrap/regression/epoch tests. Existing `core_poll` cases exercise immediate work and next-wake behavior.

### Zephyr clean target build — PASS

```sh
west build -b nrf52840dk/nrf52840 \
  /workspace/uim-wp3-b/platforms/zephyr/samples/core_boot \
  -d /tmp/uim-wp3-b3-clean -- -DUIM_ROOT=/workspace/uim-wp3-b
```

Zephyr 3.7.0 / SDK 0.17.4; exit code 0. Linker totals: FLASH 135,532 B / 1 MiB; RAM 31,424 B / 256 KiB, below the 209,715 B used ceiling. The sample sets Poll budget 1 to force backlog/immediate work; Kconfig default is 8. No C++ Simulator, Worker, DES, or OpenSSL is linked into Core.

Artifacts:

| Artifact | SHA-256 |
| --- | --- |
| `zephyr.elf` | `75f7d8918b19469489aacbdf5e640134b86ad92b042b1dc738966c36d57023a5` |
| `zephyr.hex` | `47c7b174a92d2550d0c290287d8eb8037703293f177cc558626d53183870bdb2` |
| `zephyr.map` | `5df0e107e4c775eea9a7aebd861de778a409f8e2ed21ee5b9a7d3566fdf69bd5` |

### Renode firmware lifecycle — PASS (one Robot execution, two runtime generations)

The Renode Robot test loaded the just-built ELF. It exercised Provider success, cancellation plus duplicate completion rejection, a completion queued after deadline, an unanswered Provider deadline followed by a late response, bounded queue saturation (`-ENOSPC`), stale generation rejection, and two same-deadline Core periodic sources with Poll budget 1. That workload exercised the adapter's immediate-work path (`immediate=2`). Both sources reached STOPPED and were released. Two complete Runtime start/stop/destroy cycles each verified zero live Core pool allocations after close. The UART assertions passed. The run summary reported `timeout=8 stale_generation=9 rejected=6 full=1 polls=8 immediate=2`; timeout count is diagnostic for the deliberately delayed one-millisecond workload, while each required unknown/late state, queue-full result, immediate-work path and lifecycle result was asserted by the firmware. A later B.4 test remains responsible for three clean deterministic repetitions and broader injected failures.

Command:

```sh
PATH=/workspace/.tooling/dotnet:/workspace/.tooling/west-venv/bin:$PATH \
DOTNET_ROOT=/workspace/.tooling/dotnet \
XDG_CONFIG_HOME=/tmp/uim-wp3-b3-run/xdg/config \
XDG_CACHE_HOME=/tmp/uim-wp3-b3-run/xdg/cache \
XDG_DATA_HOME=/tmp/uim-wp3-b3-run/xdg/data \
./renode-test --skip-building /tmp/UimWp3B.robot
```

Result: Robot exit code 0. Renode runtime test source was external temporary input; no Renode repository files are included in this UIM change.

## Review and integration status

- Independent review on final PR #116 Head `66cfc65aad40fb5bd20432f80daa08cd38c12866`: PASS, no blocking findings (review evidence: <https://github.com/zwdjoin/uim/pull/116#issuecomment-7992985578>).
- PR #116 exact-Head required checks passed: Zephyr Core-only, Studio Browser, Runtime, Worker ASan/UBSan, Mesh ASan/UBSan, MCU crypto, Ubuntu bootstrap, and product batch. macOS bootstrap was skipped and is not counted as passing. PR #116 was ordinarily merged as `705df83753082f0bfc0a298caf98c38ec9eebb04`; its Head is an ancestor of main. Merge-main runs `51335757568`, `51335757618`, `51335757544`, and `51335757552` succeeded.
- The subsequent WP3-B.4 Renode validation is recorded in `WP3-B4-ACCEPTANCE.md`. No physical nRF52840, RF, or power validation is claimed.
