# WP3-B.1 Acceptance Evidence — Zephyr Core-only Target

## Scope and baseline

- Work package: WP3-B.1, Zephyr Core-only target.
- UIM source baseline: `8107ff661777e3c27174d87d9d57cd521bccd643` (origin/main at worktree creation).
- Zephyr: v3.7.0, `36940db938a8f4a1e919496793ed439850a221c2`.
- Board: `nrf52840dk/nrf52840`.
- Zephyr SDK: 0.17.4; `arm-zephyr-eabi-gcc` 12.2.0.
- west: 1.3.0; CMake: 3.31.6.
- Crypto inputs are the existing Core pins: Monocypher `ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f`; TF-PSA Crypto `6315e1554bc28fddeb1d8ef7646fc06a5da6aa8e`.

## Implemented

- Added a Zephyr module and nRF52840 DK `core_boot` sample that builds the real UIM C11 Core with the MCU crypto backend. The target does not add the C++ Simulator, Worker, DES, or OpenSSL.
- The sample supplies the Core allocator from a fixed 16 KiB Zephyr heap and calls Core create/init, Runtime open/start/poll, quiesce/stop/close/destroy through the existing C API.
- The Zephyr target selects C11 and links only the Core and pinned MCU crypto dependencies. A CMake fallback preserves the Core C11 requirement for toolchains whose feature table omits `c_std_11`.
- Added a Cortex-M single-core implementation for the two GCC 64-bit relaxed atomic helpers used by the existing Core domain identity counter. It serializes each operation with Zephyr IRQ locking and memory barriers; the Core API and source behavior are unchanged.
- Removed an unused `<wchar.h>` include from Core memory code. `wchar_t` remains provided by the already included C11 `<stddef.h>`; the change permits compilation with Zephyr minimal libc and does not change runtime behavior.

## Verification

### Clean Zephyr target build — PASS

Command (from `platforms/zephyr/samples/core_boot`):

```sh
west build -p always -d /tmp/uim-wp3-b1-clean \
  -b nrf52840dk/nrf52840 -- \
  -DUIM_ROOT=/workspace/uim-wp3-b \
  -DPython3_EXECUTABLE=/workspace/.tooling/west-venv/bin/python3
```

The build completed with exit code 0, generated `zephyr.elf`, `zephyr.hex`, and `zephyr.map`, and reported FLASH 124,212 / 1,048,576 bytes and RAM 24,448 / 262,144 bytes for this B.1 boot sample. The map includes the real `uim_core` archive and its MCU crypto objects. Core compile commands use `-std=c11`. `arm-zephyr-eabi-nm -u zephyr.elf` emitted no unresolved symbols.

Artifact SHA-256:

| Artifact | SHA-256 |
| --- | --- |
| `zephyr.elf` | `ca117450a0536136d7dbe4ea06b6ff6b50d4d1c9343c046eb65ceded7e257a7f` |
| `zephyr.hex` | `102a5abc40f730a5d5519e357cf9c71291c04ac9e0f0e64ffc185ceb2eb66240` |
| `zephyr.map` | `ad62f01402fc53c92bf5638e9b4348cbcf09fa077141e93da291479f5304795f` |

### Host Core regression using MCU crypto — PASS

```sh
cmake -S . -B /tmp/uim-wp3-b1-host \
  -DUIM_CRYPTO_BACKEND=MCU -DUIM_BUILD_HOST_SIMULATOR=OFF \
  -DPython3_EXECUTABLE=/workspace/.tooling/west-venv/bin/python3
cmake --build /tmp/uim-wp3-b1-host --parallel 2
ctest --test-dir /tmp/uim-wp3-b1-host --output-on-failure
```

Result: 35/35 tests passed, including Core lifecycle, memory, handles, runtime, provider, identity, crypto backend, and C/C++ ABI tests. The C++ ABI test binaries are host regression tests; they are not part of the Zephyr firmware.

## Limits and next gate

This evidence proves a clean cross-build and link, not firmware execution. The reserved WP3-B.4 Renode startup and Runtime lifecycle validation is now complete; see `WP3-B4-ACCEPTANCE.md` and `evidence/b4/`. Independent review passed on final Head `e145e929df4b117622e740907a3878a5024a6fd8`; PR #114 was ordinarily merged as `58aa0c56b88199070dc4d7ee376f196c2bc4628e`, and the PR Head is an ancestor of main. Merge-main CI runs `51318073368`, `51318073489`, and `51318073389` succeeded; macOS bootstrap was skipped and is not counted as a pass. The reported memory figures cover this sample build only and are not the WP3-B.2 full RAM budget.

The first PR CI run (`51315576440`, pull_request event, original Head
`0c4ee59740ce2bf91366cc00e8bf0299da5f2fa1`) failed before compilation because
`action-zephyr-setup` installs the SDK but does not export
`ZEPHYR_TOOLCHAIN_VARIANT` or `ZEPHYR_SDK_INSTALL_DIR` to later steps. The
workflow now sets both explicitly to the installed SDK location. The corrected
workflow result must be read from the new PR Head; the first run is retained as
a failed environment-setup attempt and is not a passing CI result.

Build logs were captured during execution at `/tmp/uim-wp3b-b1-clean-build.log` and `/tmp/uim-wp3b-b1-final-build.log`; the build directory is `/tmp/uim-wp3-b1-clean`.
