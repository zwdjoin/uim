# PRE11 Evidence Index and Delivery Provenance

## Git provenance

- PR #139: https://github.com/zwdjoin/uim/pull/139 — **MERGED** by squash on 2026-12-26; PR head `4383ee7fe01fa90ad3aab007d2d62f300800383e`; merge commit `146ca52b8d0cc0b6c059546bcfda9061988604ae`.
- The exact PR head completed CI: 10 SUCCESS, 1 configured macOS Bootstrap SKIPPED, 0 failure, 0 pending. Run IDs: Studio `51979568707`, Studio UI `51979568711`, Bootstrap structural checks `51979568652`, WP3-B Zephyr Core-only `51979568701`.
- Head at the start of this delivery audit: `b7aebef04c875b01834b439d6bb88ee0fe8b5ddd`.
- Base/product baseline: `7d4e060928fa569fd92861b2fa59b488dd442e76`.
- Branch/worktree: `feature/wp3-c1-b1-pre11-diagnostics`, `.worktrees/pre11-diagnostics`.
- Test firmware source was produced from the working tree; its UART banner says `source_sha=worktree`, not a Git SHA. The firmware-related fixture paths under `tests/platforms/zephyr/c1b_diagnostics/{wireless,radio_probe}` are byte-identical to implementation commit `8b34420609f0345dfe432cd417a6695cf72376fa`. Later commits changed offline validation/docs, not firmware source. Do not interpret the banner as a clean-build commit stamp.
- Zephyr v3.7.0 source `36940db938a8f4a1e919496793ed439850a221c2`; Nordic HAL `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`; Zephyr SDK 0.17.4; west 1.3.0; arm-zephyr-eabi GCC 12.2.0.
- Renode Host `cfd6808b2a242d72e7adde457aaf6332ce9190ef`; Infrastructure `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`.
- macOS 26.6.2 arm64; CMake 3.29.6, Ninja 1.11.1, Apple clang 21.0.1.

## Repository checksum scope

`SHA256SUMS` contains only files tracked by Git (excluding the checksum file itself). It is intended to pass in a clean clone. It contains no path under ignored `build/`.

The eight local ELF hashes are in `BUILD_ARTIFACTS.sha256`, deliberately separate from the repository checksum. Those paths point to ignored local build outputs and are not included in a Git commit. A clean clone cannot verify them; run `sha256sum -c BUILD_ARTIFACTS.sha256` only in the original workspace while those artifacts exist. The committed manifest is an index of local artifact hashes, not a claim that the binaries are part of the repository.

`BUILD_ARTIFACTS.sha256` uses standard `sha256sum` format and was checked against all eight local files in this workspace. Build metadata, size and config fingerprints are listed below.

## Firmware build artifacts (local, ignored)

All artifacts target `nrf52840dk/nrf52840` and are Renode simulation images. `C1B_TRACE=ON` for the diagnostic runs; `OFF` only for the 56 B control. The common source `prj.conf` SHA-256 is `efba0783dbe8cc8756a3df6f673ef435f5c94d85a593448163a3e184d452a62f`; generated Zephyr `.config` SHA-256 is `6e7e79212ce8418f6cd62e9e0b5a98621a30933b5b334367bffec398251487e7` for all eight builds. Role, payload and trace flag are captured by each ignored `CMakeCache.txt` (its SHA is shown).

| Core frame / mode / role | App payload | Build configuration | ELF bytes | ELF SHA-256 |
|---|---:|---|---:|---|
| 56 B / ON / A | 0 B | `C1B_ROLE=A; C1B_TRACE=ON`; CMakeCache SHA `d5fba232858a106e0b3c90b214819bccf6a2d60c24e56a7a65d39d9567ab68a9` | 3,638,608 | `70f93c2e2a125433b5ff526d67cdbf621f8f63431f5530e467fa20268ad1ee12` |
| 56 B / ON / B | 0 B | `C1B_ROLE=B; C1B_TRACE=ON`; CMakeCache SHA `259784dbaf1cac0e730b478d1eb90848402ecc35123fa2df8b83a9dc856d0009` | 3,638,380 | `3958dafc840cfaac4315ec21ab8a34e832e1cc0ac3b46f99e4778b47b50dae76` |
| 512 B / ON / A | 456 B | `C1B_ROLE=A; C1B_TRACE=ON`; CMakeCache SHA `9f51e6bf04ec4ab33e26d54bd87239feb5ca3da7a075fda4040488008ab1d3eb` | 3,638,856 | `3dae204ec8790993bc3351addafc9b563ad502c9d6ad7e81df9f0181758e40b5` |
| 512 B / ON / B | 456 B | `C1B_ROLE=B; C1B_TRACE=ON`; CMakeCache SHA `9cc9158da86013f4d90748cef7b776ff0c90f9a610615b2abcc93ce325dc5b5e` | 3,638,636 | `c7d58a2b859efea181cd6e560e8fc6529e6ad9f3a2b35a37b7cdd4d339a10f89` |
| 1080 B / ON / A | 1024 B | `C1B_ROLE=A; C1B_TRACE=ON`; CMakeCache SHA `721adfda204b8ea416e2ba921f30c5e15d9bfc05a8a9912fdc5f8ad861994ee2` | 3,638,912 | `2cd6f634145bfab60bf5d76374ed9c2d3d850f2de1065c8f398f30bedb980cfe` |
| 1080 B / ON / B | 1024 B | `C1B_ROLE=B; C1B_TRACE=ON`; CMakeCache SHA `e88c43b727105e21ccd13482cf46f7ad0a69a9eb3dcee4b6cb90f5770dd17405` | 3,638,692 | `db16a2705dce4053fadab74ca54812969f6f5497e94a5485744a7dd280c7ab44` |
| 56 B / OFF / A | 0 B | `C1B_ROLE=A; C1B_TRACE=OFF`; CMakeCache SHA `d1e1743684729fd33538e1111a37d8756150029c455425b4139cba56aa92a42e` | 3,582,976 | `647d3d9914dc0ec5d07cbf24f64f1404d06bfbbab85fbf6adacb385d01af5553` |
| 56 B / OFF / B | 0 B | `C1B_ROLE=B; C1B_TRACE=OFF`; CMakeCache SHA `6911c6ccc2a1f332cc963f3672c5d26d1183577f518867061c9df43f0c14b62f` | 3,582,764 | `900821c5863f55f7e184199da11dce3c0557897a49dfa77389abb8b852786aa1` |

## Duplicate UART evidence

Three naming pairs were confirmed byte-identical by SHA-256 and `cmp`; one copy from each pair was removed. The canonical files retained are:

- `evidence/pre11-56-final3-A.uart.log`, `evidence/pre11-56-final3-B.uart.log`
- `evidence/pre11-512-final3-A.uart.log`, `evidence/pre11-512-final3-B.uart.log`
- `evidence/pre11-1080-final3-A.uart.log`, `evidence/pre11-1080-final3-B.uart.log`

Other runs (`final`, `final2`, `repeat1`, `repeat2`), trace-off controls, Robot XML, normalized traces and validation output have distinct names/meaning and were retained. Repository references use the canonical names.

## CI provenance

At the audited pre-revision head `b7aebef04c875b01834b439d6bb88ee0fe8b5ddd`, four GitHub Actions runs were triggered per event. Push runs: `51975383160` (Bootstrap structural checks), `51975383163` (Studio UI), `51975383167` (WP3-B Zephyr Core-only), and `51975383168` (Studio). Pull request runs: `51975389680` (Bootstrap structural checks), `51975389580` (Studio UI), `51975389604` (WP3-B Zephyr Core-only), and `51975389598` (Studio). Each event group had 10 successful jobs and one `bootstrap (macos-latest)` job skipped by workflow configuration; combined, the two event groups had 20 successful jobs and two skipped jobs. The skipped jobs are not counted as passes. These runs are historical for `b7aebef`; they must not be represented as checks on a delivery revision. Current delivery revision `19d359956672d0456650df4136f36728208506dd` was checked by the PR-event workflows below; all runs are completed:
- Studio run [51978314255](https://github.com/zwdjoin/uim/actions/runs/51978314255): runtime, worker-sanitizers (undefined), worker-sanitizers (address) — 3 SUCCESS.
- Studio UI run [51978314283](https://github.com/zwdjoin/uim/actions/runs/51978314283): studio-browser — 1 SUCCESS.
- Bootstrap structural checks run [51978314254](https://github.com/zwdjoin/uim/actions/runs/51978314254): mesh-sanitizers (undefined), bootstrap (ubuntu-latest), product-batch, mesh-sanitizers (address), MCU crypto backend (ubuntu-latest) — 5 SUCCESS; bootstrap (macos-latest) — 1 SKIPPED.
- WP3-B Zephyr Core-only run [51978314290](https://github.com/zwdjoin/uim/actions/runs/51978314290): Zephyr Core-only (nRF52840) — 1 SUCCESS.
- Total for this exact head: **10 SUCCESS, 1 SKIPPED, 0 failure, 0 pending**. The macOS skip is not counted as a pass.
- Checks page: [PR #139 checks](https://github.com/zwdjoin/uim/pull/139/checks).

## Reproduction and evidence files

From a clean checkout of the final PR branch:

```sh
sha256sum -c engineering/reports/product-mvp/wp3-c1-b/pre11/SHA256SUMS
python3 -m unittest discover -s tests/platforms/zephyr/c1b_diagnostics/tools -p 'test_*.py' -v
python3 -m py_compile tests/platforms/zephyr/c1b_diagnostics/tools/*.py
```

The clean-clone checksum intentionally does not include local ELFs. In the original workspace, separately run:

```sh
sha256sum -c engineering/reports/product-mvp/wp3-c1-b/pre11/BUILD_ARTIFACTS.sha256
```

`evidence/` contains three final-firmware runs per size, raw A/B UART logs, Robot XML, normalized JSONL and validator output, plus 56 B trace-off control evidence and the Host CTest, nRF clean build, PRE6 ancillary, IPv6 and RADIO regression logs. No RF/hardware result is claimed.
