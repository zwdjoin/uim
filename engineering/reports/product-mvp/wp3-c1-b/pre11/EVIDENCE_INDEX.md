# PRE11 Evidence Index

## Provenance

- UIM base commit: `7d4e060928fa569fd92861b2fa59b488dd442e76`.
- Worktree/branch: `.worktrees/pre11-diagnostics`, `feature/wp3-c1-b1-pre11-diagnostics`.
- Zephyr tag/source: v3.7.0, `36940db938a8f4a1e919496793ed439850a221c2`; Nordic HAL locked commit `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`.
- Zephyr SDK 0.17.4, west 1.3.0, arm-zephyr-eabi GCC 12.2.0.
- Renode Host `cfd6808b2a242d72e7adde457aaf6332ce9190ef`; Infrastructure `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`.
- macOS 26.6.2, arm64; CMake 3.29.6, Ninja 1.11.1, Apple clang 21.0.1.
- Host CTest and nRF build logs are from this task's worktree; IPv6 regression used an already existing Zephyr measurement copy with test-only pool live counters. No dependency downloads occurred.

## Reproduction

From UIM worktree root (using the existing tool environment):

```sh
python3 -m unittest discover -s tests/platforms/zephyr/c1b_diagnostics/tools -p 'test_*.py' -v
python3 -m py_compile tests/platforms/zephyr/c1b_diagnostics/tools/*.py
git diff --check
python3 tests/platforms/zephyr/c1b_diagnostics/tools/normalize_trace.py --run-id pre11-56-final3 --a engineering/reports/product-mvp/wp3-c1-b/pre11/evidence/pre11-56-final3-A.uart.log --b engineering/reports/product-mvp/wp3-c1-b/pre11/evidence/pre11-56-final3-B.uart.log --output /tmp/pre11-56.jsonl
python3 tests/platforms/zephyr/c1b_diagnostics/tools/verify_capture.py --run-id pre11-56-final3 engineering/reports/product-mvp/wp3-c1-b/pre11/evidence/pre11-56-final3-A.uart.log engineering/reports/product-mvp/wp3-c1-b/pre11/evidence/pre11-56-final3-B.uart.log
```

Repeat these commands for `repeat1`, `repeat2` and `final3` at each size. `check_wireless.py` may exit nonzero because it reports actual ACK failure; inspect its `trace_complete` separately from semantic errors.

## Evidence files

`evidence/` contains UART logs for both nodes and normalized/verified JSONL for three final-firmware runs at each frame size (`repeat1`, `repeat2`, `final3`), plus 56 B trace-off logs, parser outputs, Renode Robot XML, Host CTest, nRF clean build, PRE6 ancillary UART, Renode IPv6 Robot summary and RADIO 18/18 summary. The larger original build trees/ELFs remain in ignored `build/pre11-*` directories in this worktree; ELF SHA-256 values are recorded below and in SHA256SUMS.

## PR CI

PR [#139](https://github.com/zwdjoin/uim/pull/139) 的 head `898cd7788e91931861ce2332dedee0cba8a525fb` 上，Bootstrap structural、Studio、Studio UI、WP3-B Zephyr Core-only 的必需 checks 全部成功；macOS bootstrap 两次均 SKIPPED，未计作通过。Push run `51974632060` 与 PR run `51974663187`。PR 未合并。

## Firmware and configuration SHA-256

Full ELF builds were produced for each node and mode. Configs differ by node role/address and trace flag; all use the branch test fixture.

| Size/mode/role | Build ELF (ignored local build path) | SHA-256 |
|---|---|---|
| 56/on/A | `build/pre11-56-A/zephyr/zephyr.elf` | see SHA256SUMS |
| 56/on/B | `build/pre11-56-B/zephyr/zephyr.elf` | see SHA256SUMS |
| 512/on/A | `build/pre11-512-A/zephyr/zephyr.elf` | see SHA256SUMS |
| 512/on/B | `build/pre11-512-B/zephyr/zephyr.elf` | see SHA256SUMS |
| 1080/on/A | `build/pre11-1080-A/zephyr/zephyr.elf` | see SHA256SUMS |
| 1080/on/B | `build/pre11-1080-B/zephyr/zephyr.elf` | see SHA256SUMS |
| 56/off/A | `build/pre11-56-A-off/zephyr/zephyr.elf` | see SHA256SUMS |
| 56/off/B | `build/pre11-56-B-off/zephyr/zephyr.elf` | see SHA256SUMS |

Robot run output and normalized traces are simulator evidence only. No physical board or RF trace is claimed.
