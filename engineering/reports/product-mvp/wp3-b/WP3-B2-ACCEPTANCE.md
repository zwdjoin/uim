# WP3-B.2 Acceptance Evidence — Bounded Static Memory

## Scope and baseline

- Work package: WP3-B.2, bounded static memory and resource ledger.
- UIM base: `58aa0c56b88199070dc4d7ee376f196c2bc4628e` (WP3-B.1 merge).
- Zephyr v3.7.0: `36940db938a8f4a1e919496793ed439850a221c2`.
- Board: `nrf52840dk/nrf52840`; Zephyr SDK 0.17.4, GCC 12.2.0.

## Implementation

- Replaced the sample's general Zephyr heap use with a fixed, statically allocated backing region and fixed allocation-record table.
- The pool uses bounded first-fit search over live record ranges, supports aligned allocation, rejects invalid alignment/capacity/record exhaustion, and reuses released spans. There are no heap or system allocator calls in the adapter.
- Pool stats report requested payload bytes (committed and peak), live allocation counts, and failed allocation attempts. Alignment gaps and allocator metadata are not included in payload counters; full firmware RAM use is taken from the linker report below.
- The sample checks the allocator's live allocation count after Core destroy and reports pool stats. Core creation failure cleanup continues through the existing public Core lifecycle path.
- No `include/uim/**`, Core source, or Core runtime behavior changed.

## Tests

### MCU-backend Host Core regression — PASS

```sh
cmake -S . -B /tmp/uim-wp3-b2-host \
  -DUIM_CRYPTO_BACKEND=MCU -DUIM_BUILD_HOST_SIMULATOR=OFF \
  -DPython3_EXECUTABLE=/workspace/.tooling/west-venv/bin/python3
cmake --build /tmp/uim-wp3-b2-host --parallel 2
ctest --test-dir /tmp/uim-wp3-b2-host --output-on-failure
```

Result: 36/36 pass, including the new `zephyr_static_pool` test. It checks alignment, invalid alignment, capacity exhaustion, record-table exhaustion, incorrect and duplicate free, span reuse, peak accounting, and release to zero live allocations. Existing Core lifecycle tests cover Core create/destroy and failure rollback behavior.

### Clean Zephyr build — PASS

```sh
west build -p always -d /tmp/uim-wp3-b2-final \
  -b nrf52840dk/nrf52840 -- \
  -DUIM_ROOT=/workspace/uim-wp3-b \
  -DPython3_EXECUTABLE=/workspace/.tooling/west-venv/bin/python3
```

Build completed with exit code 0 and emitted ELF, HEX and MAP. Linker summary:

- FLASH: 123,312 B / 1,048,576 B; 925,264 B remains.
- RAM: 25,472 B / 262,144 B; 236,672 B remains.
- RAM is below the authorized 209,715 B used ceiling, leaving 236,672 B of physical RAM (more than the required 52,429 B reserve).
- ELF allocated sections: `.data` 188 B, `device_states` 8 B, `.bss` 4,241 B, `.noinit` 20,992 B. The Zephyr linker total includes Core, crypto, static pool, kernel objects, and configured stack storage; the `.noinit` pool area includes the 16 KiB backing region and record table. These section details are not added again to the total.

Artifacts:

| Artifact | SHA-256 |
| --- | --- |
| `zephyr.elf` | `8a22a8dedf01d0d8b111cb4db8b7eb31846665b56e977140cbbb230df7d3a3a9` |
| `zephyr.hex` | `93fc5f22b0a7190f51e4695efbeb6752b25f0b83f4edb041459757b15c217e0c` |
| `zephyr.map` | `b57d19f026138ba205ac3eac472543455fc0fbbc207697fe5c9b261ff96c0808` |

## Review and limits

- Independent review identified a C effective-type issue in the initial record declaration. The sample now uses the shared `uim_zephyr_pool_record_t`; the clean Zephyr build and all 36 Host tests were rerun after this correction.
- Final independent focused re-review: PASS after the effective-type correction; pool release and residual allocation checks were also covered.
- This is compile/link and Host allocator evidence. Runtime pool behavior on Renode and end-to-end Core lifecycle are reserved for WP3-B.4; no physical board or hardware validation is claimed here.
- PR #115 Head `6a5d7ec938a8313428610cc823cf192a38524e67` was ordinarily merged as `6e0890e25a6c8a51d670506abd2a672b6655a7b1`. Exact-Head CI passed for Zephyr Core-only, MCU crypto, Runtime, Studio Browser, Worker ASan/UBSan, Mesh ASan/UBSan, Ubuntu bootstrap and product batch; macOS bootstrap was skipped and is not counted as a pass. Merge-main CI runs `51322098082`, `51322097964`, `51322097971`, and `51322097902` succeeded; macOS bootstrap was skipped.
