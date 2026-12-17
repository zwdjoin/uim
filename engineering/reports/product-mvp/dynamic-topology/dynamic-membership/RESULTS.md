# Dynamic network membership and recovery

Status: implementation source commit `ee3ea9379717517830d6342ebe93695b193d8b73`; local verification 51/51 in Debug, ASan+LSan, and UBSan. Exact-Head PR CI and ordinary integration remain pending.

## Product behavior

`SimulationRuntimeSession::set_device_network_online` toggles network membership for a preconfigured Core/Host. It does not stop, destroy, or recreate that Core, and it does not grant trust: identities and trusted public keys still come from the Session's explicit simulation configuration. `set_link` remains the directional link control. Both mutations are rejected once Session shutdown starts.

An offline endpoint is excluded from peer counts; Session-level direct sends from it or to it are rejected. Each endpoint has a bounded uint64 membership generation, advanced on every online/offline transition without wrap; exhausted generation refuses the transition. Every directed link also has a bounded generation advanced on actual up/down transitions; `clear_links` preflights generation capacity and applies atomically. Each scheduled packet captures source, destination, and directed-link generations. Dispatch drops the packet if any generation changed, even if a device or link is already back up. Frames still queued by an offline Core are consumed in bounded round-robin order and counted as dropped so they cannot leak into a later online period. On rejoin, the existing signed Hello, neighbor lease, and route-discovery behavior rebuilds reachability. Core and Host lifecycle and safe close behavior are unchanged.

No C ABI, Core protocol, or formal requirement/task state changed.

## Verification

Tested from the repository root with strict project C11/C++17 defaults, GCC/G++ 14.2.0, CMake 4.5.1, Linux x86_64, OpenSSL 3.5.7.

- Debug: `cmake --preset bootstrap`; `cmake --build --preset bootstrap --parallel 4`; `ctest --preset bootstrap --output-on-failure` — 51/51 passed.
- ASan+LSan: Debug build with `-fsanitize=address -fno-omit-frame-pointer -fno-sanitize-recover=all`; `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ctest ...` — 51/51 passed.
- UBSan: Debug build with `-fsanitize=undefined -fno-omit-frame-pointer -fno-sanitize-recover=all`; `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest ...` — 51/51 passed.

Dynamic regressions cover endpoint leave/rejoin, loss of an in-flight frame, flushing a queued stale outgoing frame, neighbor lease expiry, authenticated rediscovery, multihop recovery after relay rejoin, and mutation rejection during shutdown. Existing routing replay, TTL, capacity, pending-stop recovery, remote Capability, and 1/2/10/100 Core tests remain in the full suite.

Raw build and test logs are stored beside this file; `SHA256SUMS` binds those exact bytes. These are local product verification results, not formal M0/M1 or REQ/TC acceptance. macOS remains deferred and is not marked passed.
