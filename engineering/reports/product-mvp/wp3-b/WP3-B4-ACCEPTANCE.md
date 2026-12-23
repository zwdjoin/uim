# WP3-B.4 Acceptance Evidence — Renode Single-Node Core Lifecycle

## Scope and baseline

- Work package: WP3-B.4, approved by UIM Issue #113.
- Product baseline: main includes B3 merge `705df83753082f0bfc0a298caf98c38ec9eebb04` (PR #116).
- This is a Renode software test. It does not claim physical nRF52840, RF, radio, or power validation.
- The experiment loads the actual C11 UIM Core Zephyr ELF; it does not substitute a mock Core state machine.

## Implementation and assertions

`tests/platforms/zephyr/wp3_b4_lifecycle.robot` loads the generated firmware on the pinned Renode nRF52840 platform and checks UART lifecycle markers. The firmware exercises:

- A deliberately undersized static allocator: Core creation must fail, return no Core handle, and leave no live bytes or allocations.
- A real Core Runtime close-busy condition: an outstanding cancelled/unknown operation makes the first close return `UIM_ERR_BUSY` (6) while retaining the runtime. The operation is resolved and consumed, then stop/close/destroy succeeds with zero pool allocations.
- Three sequential owner-thread Runtime generations. Each uses actual Core create/init/start, provider request and completion/cancellation, Poll, timeout, late callback, quiesce/stop/close/destroy. Each generation reports `pool_live=0`.
- Provider timeout state is checked as `OUTCOME_UNKNOWN`; late provider replies are exercised without being treated as an on-time completion. The B3 bounded completion queue, stale-generation, immediate-work, and provider paths remain active.

The timeout and stale-callback counters are diagnostic and can differ between runs. The acceptance assertions are lifecycle and state assertions, not exact timing counters.

## Build and resource evidence

Clean build command (from the UIM root):

```sh
source /workspace/wp3a1-zephyrproject/zephyr/zephyr-env.sh
PATH=/workspace/.tooling/cmake-venv/bin:/workspace/.tooling/dotnet:/workspace/.tooling/west-venv/bin:$PATH \
DOTNET_ROOT=/workspace/.tooling/dotnet \
ZEPHYR_SDK_INSTALL_DIR=/workspace/.tooling/zephyr-sdk \
west build -b nrf52840dk/nrf52840 platforms/zephyr/samples/core_boot \
  -d /tmp/uim-wp3-b4-final --pristine always -- -DUIM_ROOT=/workspace/uim-wp3-b
```

- Zephyr `v3.7.0`, source SHA `36940db938a8f4a1e919496793ed439850a221c2`.
- Zephyr SDK `0.17.4`; ARM GCC `12.2.0`.
- Renode `v1.17.1`, source SHA `e91f8232b77f0b73d8f0804da6d2b231be4af046`.
- Clean link: FLASH 136,832 B / 1,048,576 B; 911,744 B remains. RAM 31,424 B / 262,144 B; 230,720 B remains. The used RAM is below the authorized 209,715 B ceiling and exceeds the required 52,429 B reserve. This is the configured firmware image, including Core, crypto, Zephyr kernel, configured stacks, and static pool.
- The ELF map contains the Core lifecycle and Runtime symbols. A map scan found no C++/Worker/Simulator/OpenSSL link symbols.

| Artifact | SHA-256 |
| --- | --- |
| `zephyr.elf` | `f6ac974fd176407e1c374b6fcf3509694f10ee9066e3b51dd2ead24210b527cc` |
| `zephyr.hex` | `4b29b6f2bee9d6b62defae2e567247a4923140192b97b290491686831882adb8` |
| `zephyr.map` | `c0509c5277b32b83bcd8f5813ac37fd893a218b4419dda5cf89418fb283124b0` |

The pristine build output is `engineering/reports/product-mvp/wp3-b/evidence/b4/zephyr-clean-build.log`.

## Host regression and Renode repetitions

- Host MCU-backend CTest: 37/37 passed. This includes `core_runtime`, which verifies close returns busy with an outstanding operation and succeeds after the operation is resolved/consumed, and the existing static pool tests. Logs are in `evidence/b4/host-ctest.log` and `host-build.log`.
- Renode Robot: 3/3 independent runs passed against the clean ELF above. Each run contains three Runtime generations, so all nine lifecycle generations passed. The UART-capturing Robot XML and its SHA-256 are retained under `evidence/b4/repeat-{1,2,3}/robot_output.xml`.

| Evidence file | SHA-256 |
| --- | --- |
| `evidence/b4/repeat-1/robot_output.xml` | `f0c3594c236b69b85074009298e3b88438e21e845572c36e07be00362ebf81c0` |
| `evidence/b4/repeat-2/robot_output.xml` | `0872422f6d3ef0b448f5c99acc3451aff58c2c0a5c9f650b36ccdbf91bd7c735` |
| `evidence/b4/repeat-3/robot_output.xml` | `f496202c2f7d312eb9c10a2f29d16be548902dd09f12fda1115260c1206f2a2b` |
| `evidence/b4/zephyr-clean-build.log` | `6c27eb574faf4fbf860345d6de0723322a41eed592c833a01e6daa415e315f8f` |
| `evidence/b4/host-build.log` | `bf20e630799f15d00b5e23b10b0b80b70d79a5ebe27cb555ee31e92324d4d4fa` |
| `evidence/b4/host-ctest.log` | `099755338944fe1f210eb8c095e86a644ea391e9820e89d7312a20f0840549cb` |
- Command (repeat with `--results-dir .../repeat-N`):

```sh
PATH=/workspace/.venv-wp3a3-robot/bin:/workspace/.tooling/dotnet:/workspace/.tooling/west-venv/bin:$PATH \
DOTNET_ROOT=/workspace/.tooling/dotnet \
./renode-test --skip-building \
  --results-dir /workspace/uim-wp3-b/engineering/reports/product-mvp/wp3-b/evidence/b4/repeat-1 \
  --variable RENODE_ROOT:/workspace/renode-wp3-a1 \
  --variable UIM_ZEPHYR_ELF:/tmp/uim-wp3-b4-final/zephyr/zephyr.elf \
  /workspace/uim-wp3-b/tests/platforms/zephyr/wp3_b4_lifecycle.robot
```

The fixture shuts Renode down at suite teardown. No Renode process remained after each run.

## Limits and project boundary

- No `include/uim/**`, Core product source, public API/ABI, formal REQ/TC/DAG/Gate, or M0/M1 status changed. The B4 application/test/evidence additions are confined to the Zephyr sample and WP3-B report/test paths.
- No hardware was flashed. Results represent Renode single-node software validation only.

## Integration outcome

- Final B4 PR: [#117](https://github.com/zwdjoin/uim/pull/117), exact Head `6df72e5266676088a3f37d154d12e239fdec9291`.
- Independent review: PASS, no blockers; exact-head evidence at [PR review comment](https://github.com/zwdjoin/uim/pull/117#issuecomment-7993844919).
- Required PR-event checks on that exact Head passed: Zephyr Core-only run `51340472878`, Bootstrap structural checks run `51340472979` (Ubuntu bootstrap, product batch, MCU crypto, Mesh ASan and UBSan), Studio run `51340472869` (Runtime and Worker ASan/UBSan), Studio UI run `51340472941` (Studio Browser). macOS bootstrap was skipped and is not counted as pass.
- PR #117 was ordinarily merged as `2bf7e4933ca575c08d28802a787756c9ff51bc57`; the reviewed Head is an ancestor of main. Merge-main push checks on that SHA passed: Studio run `51341316008`, Studio UI run `51341315959`, Bootstrap structural checks run `51341315990`, and WP3-B Zephyr Core-only run `51341315988`. The Bootstrap macOS job was skipped and is not counted as pass.
- WP3-B product-function budget is 4/4 (PRs #114–#117); reaching that limit ends this authorization. No physical hardware validation is claimed.
- Final documentation closeout PR [#118](https://github.com/zwdjoin/uim/pull/118) at exact Head `88bed59830faf939a3f47610304e10a458c7631d` received independent review PASS and all required exact-head checks succeeded; it was ordinarily merged as `ed479275e7d91ac8e18b28a85597495d56972317`. Post-merge main CI run IDs are recorded in `HANDOVER.md` and `PROJECT_STATUS.md`; macOS remains skipped, not passed.
