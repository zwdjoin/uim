# Post RADIO merge verification manifest

Date: 2026-12-23 UTC

## Pinned inputs

- Renode: v1.17.1; outer checkout `e91f8232b77f0b73d8f0804da6d2b231be4af046`; executable reports `1.17.1+20261222gite91f8232`.
- Renode Infrastructure personal Fork PR #1 merged as `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`; PR head `3ec0d856636153dfe0d6ca3a4ae61bdfcc392acd` (same tree as model commit `6bea92f7a717522613df47bd572f4a074aaf6ed2`, tree `e4144e362c168d79f2f30835884e8a7e12fc20b7`). PR CI run `51225256872` passed.
- RADIO source SHA-256: `b30b5df83b80b3b6dc2d18f74cc40f0bb7f21d6665a5a8f3be870eb98ba40edf`.
- Zephyr v3.7.0: `36940db938a8f4a1e919496793ed439850a221c2`.
- hal_nordic: `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`.
- Zephyr SDK 0.17.4, `arm-zephyr-eabi-gcc 12.2.0`; west 1.3.0.
- Each profile built A and B firmware once, then ran three Renode trials. All nine runner exit codes are recorded separately as `*/renode.exit` and are 0.

## Commands

```sh
PATH=/workspace/.tooling/west-venv/bin:/workspace/.tooling/cmake-venv/bin:/workspace/.tooling/dotnet:$PATH \
ZEPHYR_BASE=/workspace/wp3a1-zephyrproject/zephyr \
ZEPHYR_SDK_INSTALL_DIR=/workspace/.tooling/zephyr-sdk \
RENODE_BIN=/workspace/renode-wp3-a1/renode \
WP3A_OUT=/workspace/wp3a1-postmerge-evidence \
WP3A_REPEATS=3 WP3A_RUNTIME_SECONDS=10 \
experiments/wp3-a/run.sh
```

The script exited 0 and printed that bidirectional data passed in 3 trials per profile, with successful TX completion in ALOHA/CSMA trials only. In the ACK-request profile, the app marker `A_TX_SUBMITTED` means the packet socket call returned; Zephyr driver `Result: 5` means `NRF_802154_TX_ERROR_NO_ACK`, not successful TX completion. The runner asserts this distinction for all three profiles.

Robot regression:

```sh
python /workspace/renode-wp3-a1/tests/run_tests.py --skip-building \
  --type robot /workspace/renode-wp3-a1/tests/platforms/NRF52840.robot
```

Result: suite success, 16 tests passed, 1 pre-existing UARTE test skipped. Exact console output is `nrf52840-robot-regression.log`.

## Firmware SHA-256

| Profile | Node A ELF | Node B ELF |
|---|---|---|
| ALOHA | `b3b7a6a57cf60f48d89f4162cbfa12a540d7efa79fac167e3d7baf3b93654034` | `a1c642e88aca44ffb7e9df8fbbf414ef75ac1742bb28005ab456a64e912965da` |
| ACK-request | `88d2b2f32841f0b67d1457a0975e617f06566bcc592dd3ff2395812520562860` | `e47d58de1ba0b7f1801b09cd11b8f9536eefb49aaf386529dd23f18e8ec012aa` |
| CSMA-CA | `c2424ce3eae4c442d29951b7170d514ab80de4eedca709f904980b2a7cc34d09` | `043d84e60399c8c33d3cead02a380350940c4ff2c5cd868453b2894315d5986b` |

## Result boundaries

- Nine trials: request and reverse response payloads were observed, along with successful Renode shutdown. Zephyr result 0 (TX success) was seen in the six no-ACK ALOHA/CSMA trials. The ACK-request trials returned NO_ACK (5); those were not counted as successful TX completion.
- CSMA: only idle CCA (`Channel free? 1`) observed; no busy-channel test.
- ACK: the request FCF ACK bit was set; Zephyr driver returned NO_ACK (5). Independent ACK PSDU TX/RX was not observed. ACK is not passed.
- Robot regression ran on an API-compatible Renode build whose RADIO source SHA equals the merged file, but the outer app was not rebuilt using the exact merged API tree. The Infrastructure PR CI is the exact merge-head Infrastructure build/test evidence.
- This is Renode emulation only. No physical hardware, RF or power validation.

`run-3x.log` contains the actual runner build/test output. `SHA256SUMS` covers retained artifacts in this directory except the checksum file itself.
