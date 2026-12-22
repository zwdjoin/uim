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
configurations. It checks that both ALOHA profiles deliver the request frame
to node B and that Renode does not report a TX completion to node A. It also
reproduces the CSMA-CA model gap and verifies that node B receives no frame in
that configuration. Output is kept under
`experiments/wp3-a/out` unless `WP3A_OUT` is set.

`renode/two-node.resc.in` is a template. The runner fills its firmware and
UART log paths before starting Renode; invoke the runner instead of loading the
template directly.

## Scope of the result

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
