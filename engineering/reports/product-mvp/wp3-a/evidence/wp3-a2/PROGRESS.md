# WP3-A.2 checkpoint: exact-tree build and CCA model validation

Status: PARTIAL. This checkpoint preserves the work possible without changing the Renode 1.17.1 host API or using an unverified executable. It does not claim ACK closure or UIM WP3-A acceptance.

## Exact build and evidence identity

- Renode source: v1.17.1, outer commit `e91f8232b77f0b73d8f0804da6d2b231be4af046`.
- Infrastructure source: merged Fork commit `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`, tree `d49937e93d46f602d6db5abf50c17300bf6943c2`; the requested release submodule baseline `137582ff0564c25f0bf3ea24870018c87a66f88c` is an ancestor.
- Toolchain: .NET SDK 10.0.405, CMake 3.31.6, GCC 14.2.0. Zephyr sources remain v3.7.0 (`36940db938a8f4a1e919496793ed439850a221c2`), Zephyr SDK 0.17.4.
- The exact Infrastructure assembly compiled at `src/Infrastructure/src/bin/Release/net10.0/Infrastructure.dll`, SHA-256 `b85b43800bed78a18a062b85b4c889df95aae0e54f231696d0f0dc6981d0dc6b`.
- The test assembly after adding CCA and ACK frame transfer cases was `PeripheralsTests.dll`, SHA-256 `1696071a222301b8b2e4d3443d76c31a675d48d7b64b7cc63d68d2f20c81393f`.

The clean build command was `./build.sh --skip-fetch --no-gui`, with an isolated .NET CLI home and NuGet cache. C native builds and the exact Infrastructure project completed. The complete Renode application did not build: the `SystemCPlugin` source in the v1.17.1 outer tree does not implement the newer `IMappedSegment.MappedAccess` member, and Renode's `CreationDriver.cs` calls `Machine.TryRemoveBusController`, absent from the exact Infrastructure tree (which has `TryRemoveBusControllerWrapper`). A second compile with the unrelated SystemC plugin excluded still failed at `TryRemoveBusController`. This is a source/API integration mismatch, not a RADIO test failure.

No exact-tree Renode application was produced. Runtime loaded path, assembly hash, and exact-tree Robot/E2E exit code are UNKNOWN. The earlier API-compatible Renode runs remain historical evidence only and are not used as this checkpoint's integration result.

## Actual results

| Check | Result | Evidence |
| --- | --- | --- |
| Exact Infrastructure Release compilation | PASS | Infrastructure assembly hash above; build attempt logs alongside this file |
| Existing focused `NRF52840_RadioTests` | PASS, 18/18 | Run against exact `cea1dc…` tree before adding the new CCA case |
| Medium-driven CCA busy/idle regression | PASS at model level | New test sends a legal 802.15.4 data PSDU through `IEEE802_15_4Medium`; three repetitions each observed `CCABUSY` during peer transmission and `CCAIDLE` after transmission ended; all three frames were reported delivered |
| ACK PSDU medium transfer | PASS at RADIO model level | A 5-byte ACK PSDU traversed the medium; receiver END, FCF, and sequence number matched. This does not exercise Zephyr auto-ACK or sender matching. |
| Full `PeripheralsTests` with new CCA and ACK cases | PASS, 133 passed, 5 skipped | `peripherals-regression.log` |
| Renode v1.17.1 outer application against exact merged API tree | FAIL / blocked | `outer-renode-build-api-mismatch.log`; no application artifact |
| CCA threshold/noise and analog carrier sensing | UNKNOWN / unsupported by this model abstraction | `WirelessMedium` supplies frames; `CCACTRL` threshold fields are retained for readback but the RADIO implementation classifies in-flight frame presence |
| ACK driver path | Static source path confirmed; ACK delivery UNKNOWN | Details below |
| Zephyr native and UIM ACK closure on exact app | UNKNOWN / blocked by outer build | No exact application runtime to observe frame events |
| Zephyr CSMA-CA busy-channel end-to-end | UNKNOWN / blocked by outer build | Model-level medium CCA passes; existing UIM profile only covered idle CCA |
| BLE integration regression | PARTIAL | The full peripheral suite passed, including the existing legacy-rate timing case; no exact-app BLE run was possible |

The medium tests are not real RF tests and do not prove energy-threshold detection. They use actual model radio TX and medium delivery rather than writing a software BUSY flag. The ACK test proves only that the model transports a syntactically valid ACK PSDU when explicitly transmitted by a peer radio.

## ACK source trace and observed baseline

Zephyr/HAL source at the pinned v3.7.0 checkout shows:

1. `nrf_802154_pib_init()` initializes auto-ACK to true.
2. A received frame must pass filtering, parse as a valid frame, set the ACK-request bit, and have PIB auto-ACK enabled before `nrf_802154_ack_generator_create()` runs.
3. A generated ACK is passed to `nrf_802154_trx_transmit_ack(..., ACK_IFS)`; the nRF52 RX ACK shortcut is `END_DISABLE`.
4. After original TX, the sender enters `RADIO_STATE_RX_ACK` and calls `nrf_802154_trx_receive_ack()`; the ACK parser matches the sequence/address fields.
5. The ACK timeout path reports `NRF_802154_TX_ERROR_NO_ACK`; Zephyr `ieee802154_nrf5.c` maps this to `-ENOMSG` and logs `Result: 5`.

The retained prior UIM ACK trial logs (under `../post-radio-merge/ack-1/`) show `CONFIG_ACK 0`, A's ACK-request FCF `0x8861`, B receiving that frame, and TX `Result: 5` on both nodes. These prove request and receive, plus sender timeout. They do not contain an independent medium trace of ACK generation, ACK TX, or ACK RX, so the failure point among those events is still UNKNOWN. They were not rerun against an exact-tree outer application.

## Submitted test change

The medium CCA and ACK model tests are committed to personal Fork branch `feature/wp3-a2-radio-ack-cca` at `c44c50e3fc238d40c2dc9280cfc6378193bc90a5`, test file SHA-256 `f162350db15e969716772c17041d3e902697c7532bd3aad712a3fff127804c1c`. Fork PR [#3](https://github.com/zwdjoin/renode-infrastructure/pull/3) is OPEN; exact-head CI was IN_PROGRESS at this checkpoint and no formal Review exists. This test-only PR is not merged.

## Blocking decision and next work

To run the remaining driver/native/UIM E2E checks without using a stale executable, maintainers need to choose one route:

1. Authorize a Renode host commit/version whose API matches the exact Infrastructure merge tree, then record that actual host version; or
2. Authorize the minimum Renode 1.17.1 host compatibility changes required for `IMappedSegment.MappedAccess` and `TryRemoveBusController`, outside the current RADIO-only Infrastructure write scope.

Until that choice, keep the exact-app ACK and Zephyr CSMA busy checks UNKNOWN. Continue with source/model tests and preserve all WP3-A.1 evidence. No UIM Core, Worker, HAL, formal REQ/TC/DAG/Gate, physical MCU, RF, or power work was changed or started.
