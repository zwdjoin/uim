# WP3-A experiment record

## Baseline and authorization

- UIM base: `8107ff661777e3c27174d87d9d57cd521bccd643` (main after WP2-A and
  its closeout record were integrated).
- Scope: Issue #106 approved WP3-A only: a Zephyr nRF52840 two-node Renode
  IEEE 802.15.4 MAC compatibility experiment. No product firmware, Core API,
  CMake, Worker, 6LoWPAN, UDP, security, multihop, or physical hardware work.
- Product changes: none. All additions are in `experiments/wp3-a/` and this
  report directory.

## Toolchain provenance

- Zephyr: v3.7.0, commit `36940db938a8f4a1e919496793ed439850a221c2`.
- `hal_nordic`: `ab5cb2e2faeb1edfad7a25286dcb513929ae55da`.
- `cmsis`: `4b96cbb174678dcd3ca86e11e1f24bc5f8726da0`.
- west: 1.3.0; Python: 3.12.14, isolated venv.
- Zephyr SDK: 0.17.4, ARM GCC 12.2.0.
- Renode: 1.17.1 (`1.17.1+20261123gite91f8232b`), portable official asset;
  SHA-256 `ac94177678f0ad8f76f0a95bb1b8ad666b448d9a71545b1a06c80b3a847f8d9c`.
- Zephyr SDK 0.17.4 release assets were checked against GitHub's release
  asset digests: minimal bundle `a7258bf50c892c4669712b2aacdfcd5e303245bcf36cb458a296039a664594f5`,
  ARM toolchain `1b61084fe12076a3639aa2d028b5258f41eb3d0f7d46a16264949e1d213f1915`,
  hosttools `6b57d3787c66e57c434f00b25d4599b16264f34ae842e02aefe166e22b650f65`.
- Linux: Debian 13 x86_64. No physical display or hardware was used.
- Reproduction command: `experiments/wp3-a/run.sh` with `ZEPHYR_BASE`,
  `ZEPHYR_SDK_INSTALL_DIR`, and `RENODE_BIN` set as documented in the probe
  README. The three-profile runner completed; it confirmed one-way receive
  under ALOHA, reverse-response timeout under both ALOHA profiles, and the
  CSMA-CA model gap.

Firmware SHA-256 (A/B roles built from the same app source):

| Medium config | Node A ELF SHA-256 | Node B ELF SHA-256 |
|---|---|---|
| ALOHA | `3f3d57f6d69bf4f6d29d4fd3f3ea769d86e5d17d69bd6ceb91407052acfa3458` | `dc62084f2c1bc16ef78ec74e8740c4ea812899e527ff8b9e8e385b2b18124d3f` |
| ACK-request ALOHA | `f2efb50dff6093d7180e1646ba728aa5608985e967c95700e3fe00eb9e042a1e` | `814bd4834c9a1a11e368f9d10259de86fcdc291d962a3ddac660f4b941cf3ab6` |
| CSMA-CA | `c69857d58844e5eb4aacc22d0b94580e5eec5c3afe40f621c3c95a683242fe7d` | `eb27758a5f7fde0281c507eab570e37fab46f4b5bc2eae284c2ebd93080162a4` |

## Original pre-fix probe result (historical)

The two firmware roles use Zephyr's Nordic IEEE 802.15.4 driver and raw
`AF_PACKET/SOCK_RAW` sockets. Frames use IEEE 802.15.4-2006 data frame format,
PAN `0xCAFE`, channel 26, short addresses `0x0001` and `0x0002`, sequence 7,
and the payload `UIM-REQ`. No IP/UDP or 6LoWPAN is enabled.

| Mode | Node B receive | Node A TX completion | Evidence |
|---|---|---|---|
| ALOHA (CCA bypassed) | `B_RX_OK seq=7 payload=UIM-REQ len=16`, then `B_RX_DONE` | `sendto()` remains blocked after `A_SENDING`; no `A_TX_DONE` | UART capture and Renode log in `evidence/` |
| ALOHA with ACK-request FCF | `B_RX_OK seq=7 payload=UIM-REQ len=16`, then `B_RX_DONE` | Remains blocked; no `A_TX_DONE`; ACK transmit/receive is **UNKNOWN** | UART capture and Renode log in `evidence/` |
| CSMA-CA | No `B_RX_OK` | No completion | Renode reports unhandled `CCAEDTHRES` radio register; UART capture and Renode log in `evidence/` |

For both ALOHA profiles, node B logs `B_TX_START seq=8 payload=UIM-RSP` and
calls `sendto()` for a response. Node A's independent raw-socket receive
thread reports `A_RX_FAIL len=-1 errno=11` after its 3-second timeout. Node B
does not return from its send call; Renode logs unhandled `PHYEnd` on that
radio as well. The expected two-way MAC exchange is therefore **not achieved**.

The ACK profile is reproducible in the runner, but it does not prove ACK
transmission or reception: the sender cannot return from `sendto()` because
the model does not signal TX completion. Renode also reports unhandled
`PHYEnd`, `CRCError`, and `Sync` radio registers, plus some timer shortcut
registers. The Zephyr packet receive path demonstrates that the RX
interrupt/driver path delivered a frame, but no interrupt count or TX-end
interrupt evidence is available. DMA counters/events are not exposed by this
probe. Therefore the result is **partial compatibility evidence**, not a
complete MAC pass. The Issue #106 bidirectional acceptance condition remains
unmet. ACK, CCA, TX-completion, and detailed interrupt/DMA behavior remain
unresolved in this emulator model.

## Build and runner

Reproduction command:

```sh
ZEPHYR_BASE=/path/to/zephyr \
ZEPHYR_SDK_INSTALL_DIR=/path/to/zephyr-sdk-0.17.4 \
RENODE_BIN=/path/to/renode \
experiments/wp3-a/run.sh
```

The first iterations exposed and fixed experiment-only issues (Kconfig root
source, minimal libc for the SDK's Picolibc hook mismatch, POSIX packet socket
configuration, and shell variable initialization). No UIM product file was
changed. The completed runner is the reproducible test entry point; exact
post-run ELF hashes and raw logs are recorded alongside this report.

The full runner's build output is `evidence/full-run-build.log`; per-node UART
and Renode monitor logs are in the same `evidence/` directory. Their SHA-256
manifest is:

| File | SHA-256 |
|---|---|
| `aloha-node-a.uart.log.gz` | `5dc7864eaadeaddcbf4a9159c959446f0c0cd8fe88a85436e0c589ada0e7caea` |
| `aloha-node-b.uart.log.gz` | `a6ddfc28736cc690a0149746411e8e5e007f52e745a4aa6166fd3cd2267ad38c` |
| `aloha-renode.log.gz` | `38fc666087cca66dd9e5ffef8443bfe3aea97d9f9ec7a8b04138e695b6cdead0` |
| `ack-node-a.uart.log.gz` | `5dc7864eaadeaddcbf4a9159c959446f0c0cd8fe88a85436e0c589ada0e7caea` |
| `ack-node-b.uart.log.gz` | `a6ddfc28736cc690a0149746411e8e5e007f52e745a4aa6166fd3cd2267ad38c` |
| `ack-renode.log.gz` | `2ce29181677e6037c44795da8df2a5e8a59cebdb809870ae82533f60d8609bdd` |
| `csma-node-a.uart.log.gz` | `5dc7864eaadeaddcbf4a9159c959446f0c0cd8fe88a85436e0c589ada0e7caea` |
| `csma-node-b.uart.log.gz` | `cb878debaed3be3f1b105e37a8abb18ac5282ec21e9c2cf10aac26218150c0cb` |
| `csma-renode.log.gz` | `0c6028e927d7b1f4fd801f7bd7c3ad4e7425699cd43b10b00cb14f6b27bc6a1e` |
| `full-run-build.log` | `ed61b5492e06b85fba1256faa783efbf43be5b52c6ecb2e12cc73dfeaf98c401` |

## Validation boundary

This result does not validate the IEEE 802.15.4 radio on real nRF52840 devices,
RF characteristics, timing, interoperable ACK behavior, CCA, or DMA details.
Renode's missing peripheral events prevent those conclusions. WP3-A identifies
an emulator model gap and supplies a reproducible MAC receive probe. It does
not authorize WP3-B/WP3-C or MCU product integration.

## Post RADIO model merge (2026-12-23)

Renode Infrastructure Fork PR #1 is merged at `cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`; its exact PR head CI run `51225256872` passed the Infrastructure Release build and full PeripheralsTests. The three WP3-A profiles were each repeated three times against the post-merge RADIO source. All nine runs exited 0 and observed A-to-B request delivery, B response TX, and B-to-A response delivery. Successful A TX completion (`Result: 0`) was observed only in the six no-ACK ALOHA and CSMA trials. The three ACK-request trials ended with `NO_ACK` (`Result: 5`). The CSMA runs observed the idle CCA result only. See `evidence/post-radio-merge/RUN-MANIFEST.md`, the per-run compressed UART/Renode logs, and `SHA256SUMS`.

ACK-request trials used FCF `0x8861`, but Zephyr v3.7.0 logged TX result 5 (`NRF_802154_TX_ERROR_NO_ACK`). ACK transmit/receive therefore remains unverified and does not pass the WP3-A ACK criterion. The packet socket's submitted-length return is not ACK evidence. The Robot nRF52840 regression passed 16 tests and skipped the pre-existing UARTE case; its build used an API-compatible pre-rebase checkout whose RADIO source hash matches the merged file, not the exact merged outer Renode tree. The merge PR CI provides the precise merge-head Infrastructure build/test evidence.

No physical hardware/RF/power testing was performed. The full WP3-A acceptance remains PARTIAL; the original and post-fix evidence are retained separately and the older pre-fix findings remain historical.
