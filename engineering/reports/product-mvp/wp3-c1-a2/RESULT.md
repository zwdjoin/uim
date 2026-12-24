# WP3-C1-A.2 IPv6 UDP Adapter and peer endpoint validation

Date: 2026-12-24 UTC
Authorization: UIM Issue #130
Base: `main` / PR #129 merge `7f3eb937449cc0e3ad0996038eb0031d8c0a2168`
Worktree: `/workspace/uim-wp3-c1-a2`
Branch: `feature/wp3-c1-a2-ipv6-peer-endpoint`

## Scope and implementation

The change stays in the Zephyr adapter, its sample, and platform tests. It does not change `core/**`, `include/uim/**`, Core API/ABI, Core Wire Format, Nordic drivers, or Renode models.

- Added an optional IPv6 UDP adapter configuration. A fixed-capacity peer table maps opaque 64-bit Core locators to full 128-bit IPv6 addresses, UDP ports, and link-local interface scopes. A locator is not treated as device identity or authentication.
- IPv6 TX resolves only configured destination locators. IPv6 RX parses the frame source locator, resolves it in the peer table, then checks the complete IPv6 address and UDP port before queue admission. Scope is checked for link-local addresses. For `::1` and global addresses Zephyr may report the ingress interface index as `sin6_scope_id`; that index is not part of those address endpoints and is ignored.
- Kept IPv4-only configurations buildable with `CONFIG_UIM_ZEPHYR_UDP_IPV6=n`. The adapter returns `-ENOTSUP` when IPv6 support is disabled. The sample skips the IPv6 E2E while retaining IPv4 tests.
- Kept the IPv4 configured Core payload limit at 64 bytes. IPv6 configures the existing Core messaging interface for its 1024-byte payload limit, producing a 1080-byte complete Core frame. No new fragmentation, retransmission, or Core-level protocol was added.
- RX remains on the bounded queue and Owner-only `uim_core_runtime_message_deliver_at` path. A successful `sendto` is counted only as local socket acceptance, not remote delivery. TX frame ownership transfers only after copying to the bounded TX queue.
- Fixed F1 resource role attribution by naming the UDP receiver thread and requiring exactly one matching analyzer record in the test-hook build.

## Core-to-Core IPv6 loopback evidence

The final nRF52840 Zephyr test firmware ran in Renode with Zephyr's IPv6 loopback interface. This is an IPv6 UDP virtual-network test; it is not 6LoWPAN, radio, wireless, or physical MCU validation.

The sample creates real UIM Core instances at both ends. For each request, the peer calls `uim_core_runtime_message_deliver_at`, reads the message using Core Messaging, sends a Core response through Core Messaging, and the local Owner calls `DeliverAt` for the response. The local Core validates message type, opaque source locator, payload length, and every payload byte against the deterministic pattern.

| Payload | Complete Core frame | Result |
|---:|---:|---|
| 0 B | 56 B | PASS |
| 456 B | 512 B | PASS |
| 1024 B | 1080 B | PASS, repeated three times |

Final aggregate marker from Renode: `UIM_IPV6_CORE_UDP_E2E_OK frames=5 max_frame=1080 local_socket_accepts=5 peer_core_rx_tx=5 local_core_deliver=5 endpoint_mismatch_rejected=1`. The extra datagram used a valid header source locator from an incorrect source UDP endpoint and was rejected before queueing (`queued=0`).

The pre-existing IPv4 Core/UDP loopback also passed. The latest complete test also ran the Issue #128 lifecycle regressions: 30 deterministic `sendto` failure + Stop/Join/Close cycles, 30 active-RX Close/Join cycles, and 30 Join-timeout/resource-retention/retry cycles, followed by generation isolation.

## Verification

| Check | Result | Evidence |
|---|---|---|
| Host Debug CTest | PASS, 73/73 | `evidence/host-ctest.log` |
| nRF52840 product clean build/link, IPv6 enabled | PASS | `evidence/zephyr-product-clean-build.log` |
| nRF52840 test-hook clean build/link | PASS | `evidence/zephyr-test-clean-build.log` |
| nRF52840 IPv4-only clean build/link (`NET_IPV6=n`) | PASS | `evidence/zephyr-ipv4-only-clean-build.log` |
| Renode / Zephyr 3.7 IPv6 and IPv4 E2E | PASS, 1/1 final exact test | `evidence/renode-robot-output.xml`, `evidence/renode.log` |
| IPv6 config, locator lookup, endpoint and link-local scope tests | PASS | CTest `zephyr_udp_endpoint` |
| Diff whitespace check | PASS | `git diff --check` before documentation integration; rerun before commit |
| Independent source review | PASS | Read-only review of final implementation; see `INDEPENDENT-REVIEW.md` |
| GitHub PR CI and merge | PASS | PR #131 exact Head `70d4a1261483c499103ad712ee77b9d23840346b`; all required checks passed and PR squash-merged as `2f634fd9faf82f7d928aa0a088ea8cdc325e95bc` |

Earlier failed experiments are preserved under `evidence/diagnostics/`: IPv4 peer pool budget regression, IPv6 peer pool capacity exhaustion, `::1` ingress scope mismatch, and a Robot wait-order issue. Each was diagnosed and corrected; none was hidden or counted as passing.

## Resource measurements

Measurements are from the actual nRF52840 link output and Renode thread analyzer. Linker RAM is static linked usage, not total runtime peak RAM.

| Resource | Measured result |
|---|---:|
| Product FLASH (IPv6 enabled) | 208,196 B / 1 MiB |
| Product static RAM (IPv6 enabled) | 138,720 B / 256 KiB |
| Test-hook FLASH | 214,284 B / 1 MiB |
| Test-hook static RAM | 141,792 B / 256 KiB |
| Owner stack configured / high-water | 8,192 / 4,368 B |
| UDP RX stack configured / high-water | 6,144 / 4,000 B |
| Owner Core pool capacity / peak / live after shutdown | 16,384 / 7,488 / 0 B |
| Peer Core pool capacity / peak / live after shutdown | 32,768 / 23,248 / 0 B |
| RX queue capacity / peak | 4 / 4 frames |
| TX queue capacity / peak | 4 / 1 frames |
| Runtime total RAM peak | UNKNOWN |
| Network stack per-thread high-water attribution | UNKNOWN |
| Physical nRF52840 stack and RAM behavior | NOT TESTED |

IPv4-only clean build used 184,188 B FLASH and 115 KiB static RAM. The peer Core pool increase is static test/sample allocation for the maximum 1024-byte Core Messaging configuration; this is included in the linked RAM figure. Network buffers and Zephyr kernel reservations are included in linked static RAM; this report does not claim a separately measured runtime high-water for those buffers.

## Versions and reproducibility

- UIM source base: `7f3eb937449cc0e3ad0996038eb0031d8c0a2168` (the implementation is the worktree diff on the feature branch).
- Zephyr: `v3.7.0`, source SHA `36940db938a8f4a1e919496793ed439850a221c2`.
- Zephyr SDK: `0.17.4`; `arm-zephyr-eabi-gcc 12.2.0`.
- west `1.3.0`, CMake `3.31.6`.
- Renode `v1.17.1`, source SHA `e91f8232b77f0b73d8f0804da6d2b231be4af046`; Robot Framework `6.1`.
- Full commands, artifact hashes, and exact build ELF/HEX/MAP hashes are in `evidence/RUN-MANIFEST.json` and `evidence/SHA256SUMS`.

## Boundaries and remaining work

This validates an IPv6 UDP adapter using virtual loopback and real Zephyr/Core firmware in Renode. It does not validate a physical nRF52840, real wireless, 6LoWPAN, MAC ACK behavior, multi-hop, address discovery, endpoint update/re-authentication, or production identity. Locator-to-endpoint mapping is a static configuration; it is not a dynamic peer discovery system.

Issue #130 remains the sole implementation scope: no C1-B, C2, or C3 work was started. Formal REQ/TC/DAG/Gate/M0/M1 states are unchanged. Local tests and independent review do not substitute for exact-Head GitHub CI, formal PR review, or ordinary integration.
