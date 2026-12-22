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
- Linux: Debian 13 x86_64. No physical display or hardware was used.
- Reproduction command: `experiments/wp3-a/run.sh` with `ZEPHYR_BASE`,
  `ZEPHYR_SDK_INSTALL_DIR`, and `RENODE_BIN` set as documented in the probe
  README. It completed with both expected-result assertions.

Firmware SHA-256 (A/B roles built from the same app source):

| Medium config | Node A ELF SHA-256 | Node B ELF SHA-256 |
|---|---|---|
| ALOHA | `22674c4166a678f5ba14965ea36b4c4b21fc5f265c13d791de969f5ab7b0b06d` | `4a2614dfef8dc283a2b491c67abdc7fa279ca3cd4e8a47467f7619f0bbf5c183` |
| CSMA-CA | `0598b13e19f5f1fd0f620c438f93c6f10b3164b3804acfa727c3a24414a2f46a` | `04f414e535a90876cf882e3dcfca2caa4626f9f408503aea4d405d0f9e6f5f21` |

## Probe and actual result

The two firmware roles use Zephyr's Nordic IEEE 802.15.4 driver and raw
`AF_PACKET/SOCK_RAW` sockets. Frames use IEEE 802.15.4-2006 data frame format,
PAN `0xCAFE`, channel 26, short addresses `0x0001` and `0x0002`, sequence 7,
and the payload `UIM-REQ`. No IP/UDP or 6LoWPAN is enabled.

| Mode | Node B receive | Node A TX completion | Evidence |
|---|---|---|---|
| ALOHA (CCA bypassed) | `B_RX_OK seq=7 payload=UIM-REQ len=16`, then `B_RX_DONE` | `sendto()` remains blocked after `A_SENDING`; no `A_TX_DONE` | UART capture and Renode log in `evidence/` |
| CSMA-CA | No `B_RX_OK` | No completion | Renode reports unhandled `CCAEDTHRES` radio register; UART capture and Renode log in `evidence/` |

An initial ACK-requesting attempt also delivered the request to node B, but
the sender did not complete and a data-level response could not complete. It
does not establish automatic ACK reception. Renode also reports unhandled
`PHYEnd`, `CRCError`, and `Sync` radio registers, plus some timer shortcut
registers. DMA counters/events are not exposed by this probe. Therefore the
result is **partial compatibility evidence**, not a successful complete MAC
experiment. CCA, ACK, TX-completion, and DMA behavior remain unresolved in
this emulator model.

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
| `aloha-renode.log.gz` | `5f9430ef7bd1f15105d930f655ef79c2c7bd9bbdfdcac9a11aa6dd2db9406dea` |
| `csma-node-a.uart.log.gz` | `9eebbc609f1bff804cda376f5fa4bf6c4b57c2895fbf7870b36a6a2b0d63b117` |
| `csma-node-b.uart.log.gz` | `cb878debaed3be3f1b105e37a8abb18ac5282ec21e9c2cf10aac26218150c0cb` |
| `csma-renode.log.gz` | `677b333c81a7e0ae0bb3abb0ade41c094f9da2e90750f7e171110b67675b372a` |
| `full-run-build.log` | `24b45e06bdbd0a4e4ea37d86bca8db49d7f6e4c89d861bd5e1280a08c93c25ef` |

## Validation boundary

This result does not validate the IEEE 802.15.4 radio on real nRF52840 devices,
RF characteristics, timing, interoperable ACK behavior, CCA, or DMA details.
Renode's missing peripheral events prevent those conclusions. WP3-A identifies
an emulator model gap and supplies a reproducible MAC receive probe. It does
not authorize WP3-B/WP3-C or MCU product integration.
