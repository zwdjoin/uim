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
  README. It completed with both expected-result assertions.

Firmware SHA-256 (A/B roles built from the same app source):

| Medium config | Node A ELF SHA-256 | Node B ELF SHA-256 |
|---|---|---|
| ALOHA | `e449627e378f29fe98eb1479dac01793c654cfe2f17437f78e02f2f8c75e7438` | `7ff276248b8b359dbc3fbd5d23ceac7d2516a1903fe61d3a67d83aa874661261` |
| ACK-request ALOHA | `0dfd8df085555f6e167221ebea495f2e8605afed1a63ad4bbecad51f2ea7501d` | `682541012d64c5c8655286d1a86d6d8016466e94a2062909aeb5553dcea5d515` |
| CSMA-CA | `addc8a955ab9683c4faab9f461b1fa8b8979129c732bd2f73a1e827edc922d02` | `d1c3965d8571fd4180d10d4ab7a949e71c830a8fe6f8e643678ca475b621d87a` |

## Probe and actual result

The two firmware roles use Zephyr's Nordic IEEE 802.15.4 driver and raw
`AF_PACKET/SOCK_RAW` sockets. Frames use IEEE 802.15.4-2006 data frame format,
PAN `0xCAFE`, channel 26, short addresses `0x0001` and `0x0002`, sequence 7,
and the payload `UIM-REQ`. No IP/UDP or 6LoWPAN is enabled.

| Mode | Node B receive | Node A TX completion | Evidence |
|---|---|---|---|
| ALOHA (CCA bypassed) | `B_RX_OK seq=7 payload=UIM-REQ len=16`, then `B_RX_DONE` | `sendto()` remains blocked after `A_SENDING`; no `A_TX_DONE` | UART capture and Renode log in `evidence/` |
| ALOHA with ACK-request FCF | `B_RX_OK seq=7 payload=UIM-REQ len=16`, then `B_RX_DONE` | Remains blocked; no `A_TX_DONE`; ACK transmit/receive is **UNKNOWN** | UART capture and Renode log in `evidence/` |
| CSMA-CA | No `B_RX_OK` | No completion | Renode reports unhandled `CCAEDTHRES` radio register; UART capture and Renode log in `evidence/` |

The ACK profile is reproducible in the runner, but it does not prove ACK
transmission or reception: the sender cannot return from `sendto()` because
the model does not signal TX completion. Renode also reports unhandled
`PHYEnd`, `CRCError`, and `Sync` radio registers, plus some timer shortcut
registers. The Zephyr packet receive path demonstrates that the RX
interrupt/driver path delivered a frame, but no interrupt count or TX-end
interrupt evidence is available. DMA counters/events are not exposed by this
probe. Therefore the result is **partial compatibility evidence**, not a
complete MAC pass. ACK, CCA, TX-completion, and detailed interrupt/DMA behavior
remain unresolved in this emulator model.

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
| `aloha-node-a.uart.log.gz` | `9eebbc609f1bff804cda376f5fa4bf6c4b57c2895fbf7870b36a6a2b0d63b117` |
| `aloha-node-b.uart.log.gz` | `be0a5f1a87c2919403d690c4f5a644dc602b0abd35a5fca2f04b415636bbfdf0` |
| `aloha-renode.log.gz` | `b4a332e25e83136656ade8c9d57bcbb497564038cb998edefa62b82271238620` |
| `ack-node-a.uart.log.gz` | `9eebbc609f1bff804cda376f5fa4bf6c4b57c2895fbf7870b36a6a2b0d63b117` |
| `ack-node-b.uart.log.gz` | `be0a5f1a87c2919403d690c4f5a644dc602b0abd35a5fca2f04b415636bbfdf0` |
| `ack-renode.log.gz` | `cf90b0a7f6109b379dbc6c7e6c793bf096d6477876cc2255ba8fbd16eba7d29b` |
| `csma-node-a.uart.log.gz` | `9eebbc609f1bff804cda376f5fa4bf6c4b57c2895fbf7870b36a6a2b0d63b117` |
| `csma-node-b.uart.log.gz` | `cb878debaed3be3f1b105e37a8abb18ac5282ec21e9c2cf10aac26218150c0cb` |
| `csma-renode.log.gz` | `3473c68c915589c1f2aaa58d4dcfddc089d6dda0ea3f9c907a5fa29b83047ef9` |
| `full-run-build.log` | `ec5fe387a1aa66092981f9b51340c14534a2da90208438cbc9ecfc9210cbe893` |

## Validation boundary

This result does not validate the IEEE 802.15.4 radio on real nRF52840 devices,
RF characteristics, timing, interoperable ACK behavior, CCA, or DMA details.
Renode's missing peripheral events prevent those conclusions. WP3-A identifies
an emulator model gap and supplies a reproducible MAC receive probe. It does
not authorize WP3-B/WP3-C or MCU product integration.
