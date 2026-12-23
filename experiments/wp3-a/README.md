# WP3-A: nRF52840 IEEE 802.15.4 MAC probe

This is an isolated compatibility experiment. It is not UIM product firmware,
does not modify Core APIs, and does not claim validation on physical hardware.

The Zephyr 3.7.0 probe builds two nRF52840 images and probes raw IEEE 802.15.4
data PSDUs over Renode's wireless medium. It deliberately has no
IPv4, IPv6, UDP, TCP, 6LoWPAN, or application transport layer.

## Reproduction

Install Zephyr 3.7.0 with its west manifest, Zephyr SDK 0.17.4, west, Ninja,
and Renode 1.17.1. Then set these variables and run the script:

```sh
export ZEPHYR_BASE=/path/to/zephyr
export ZEPHYR_SDK_INSTALL_DIR=/path/to/zephyr-sdk-0.17.4
export RENODE_BIN=/path/to/renode
experiments/wp3-a/run.sh
```

The runner builds A/B in no-ACK ALOHA, ACK-request ALOHA, and CSMA-CA
configurations. By default it repeats each profile three times. It asserts TX
completion and bidirectional request/response data delivery in each run. The
ACK-request profile separately asserts the ACK-request FCF and the Zephyr
driver's `NO_ACK` result; it does not treat socket `sendto` success as proof of
MAC ACK success. The CSMA-CA assertion checks the observed idle-channel path
(`Channel free? 1`); it does not cover a busy-channel result. Output is kept
under `experiments/wp3-a/out` unless `WP3A_OUT` is set. `WP3A_REPEATS` and
`WP3A_RUNTIME_SECONDS` can set the repeat count and bounded Renode lifetime.

`renode/two-node.resc.in` is a template. The runner fills its firmware and
UART log paths before starting Renode; invoke the runner instead of loading the
template directly.

## Scope of the original pre-fix result

The experiment confirms Zephyr/nRF driver initialization, interface setup,
raw socket injection, and reception of a valid request frame on the peer when
CCA is bypassed with ALOHA. A reverse response is attempted but not observed
at node A. Renode 1.17.1 leaves CCA-related radio registers unhandled, and
does not signal `PHYEnd`; consequently Zephyr TX calls do not complete. The
ACK-request profile verifies that the peer sees the data PSDU with the
ACK-request bit set, but cannot establish whether an ACK was emitted or
received. CCA correctness and bidirectional MAC exchange are therefore not
validated.

The one-way RX path reaches Zephyr's packet socket through the radio/driver
interrupt path, as demonstrated by the received payload. The separate reverse
receiver times out. No IRQ count or TX-end IRQ evidence is exposed, so
interrupt behavior beyond the one-way receive-path observation is unknown.
DMA behavior is not independently counted or traced and remains unknown.
These are model limitations, not evidence of hardware behavior. No real
nRF52840 board was used.

## Post RADIO merge checkpoint

After Renode Infrastructure PR #1 merged into the personal Fork, the current
probe was rebuilt and executed three times for each profile (nine runs total).
All nine Renode sessions exited 0. Each run observed node B receiving
`UIM-REQ`, node B starting/sending `UIM-RSP`, and node A receiving the
response. The six no-ACK ALOHA and CSMA runs also observed successful node A
TX completion (`Result: 0`). The ACK-request runs ended with Zephyr
`NO_ACK` (`Result: 5`) and are not counted as successful TX completion. CSMA
runs logged the idle CCA result
`Channel free? 1` before transmitting. This is evidence for the idle CCA path
only; busy-channel behavior was not exercised.

The ACK-request runs set FCF `0x8861` on the request and response. Zephyr's
nRF driver logged `Result: 5`, which its v3.7.0 source defines as
`NRF_802154_TX_ERROR_NO_ACK`. The raw packet socket returned the submitted
length, but this does not establish ACK transmission or reception. ACK support
therefore remains **unverified / model limitation**, and this evidence does
not meet the ACK acceptance criterion.

The run used Renode v1.17.1 (outer build based on `e91f8232`), Zephyr v3.7.0
(`36940db938a8f4a1e919496793ed439850a221c2`), Zephyr SDK 0.17.4
(`arm-zephyr-eabi-gcc 12.2.0`), and the Infrastructure model tree merged by
Fork PR #1 (`cea1dc01d6dbe9118b1514d4a2be1ce70e4dd3d9`). The merged RADIO
source SHA-256 is recorded with the run manifest. The model PR's CI run
`51225256872` passed its Infrastructure Release build and PeripheralsTests.
An NRF52840 Robot regression was also rerun on the available v1.17.1 build:
all non-skipped cases passed, with the pre-existing UARTE case skipped. The
Robot binary was built against the pre-rebase API-compatible model checkout;
its RADIO source has the same SHA-256 as the merged source, while the merged
commit additionally migrates API/test registration. Therefore this is a
RADIO-source regression result, not a claim that the latest outer Renode
application was rebuilt from the exact merged API tree.

The nine run logs, per-run exit status and generated scripts are retained in
`evidence/post-radio-merge/`, with a SHA-256 manifest. Firmware ELF hashes,
versions and exact commands are in that directory's `RUN-MANIFEST.md`. No
physical hardware, RF or power test was performed. WP3-A remains partial until
ACK behavior and all originally required acceptance evidence are resolved.
