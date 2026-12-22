# WP3-A: nRF52840 IEEE 802.15.4 MAC probe

This is an isolated compatibility experiment. It is not UIM product firmware,
does not modify Core APIs, and does not claim validation on physical hardware.

The Zephyr 3.7.0 probe builds two nRF52840 images and exchanges one raw
IEEE 802.15.4 data PSDU over Renode's wireless medium. It deliberately has no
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

The runner builds A/B in ALOHA and CSMA-CA configurations. It checks that
ALOHA delivers the request frame to node B and that Renode does not report a
TX completion to node A. It also reproduces the CSMA-CA model gap and verifies
that node B receives no frame in that configuration. Output is kept under
`experiments/wp3-a/out` unless `WP3A_OUT` is set.

## Scope of the result

The experiment confirms Zephyr/nRF driver initialization, interface setup,
raw socket injection, and reception of a valid request frame on the peer when
CCA is bypassed with ALOHA. Renode 1.17.1 leaves CCA-related radio registers
unhandled, and the model does not signal `PHYEnd`; consequently Zephyr's TX
call does not complete. The request/response test therefore cannot establish
ACK completion, CCA correctness, or reliable repeated TX in this model.

DMA behavior is only exercised indirectly by a received frame. There is no
independent DMA event/counter evidence in this experiment. These are model
limitations, not evidence of hardware behavior. No real nRF52840 board was
used.
