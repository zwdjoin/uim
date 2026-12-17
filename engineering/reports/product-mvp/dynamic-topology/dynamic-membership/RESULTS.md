# Dynamic network membership and recovery

Status: implementation source commit `4d0193550b84fa59755a6c9f8875862e5af35c6f`; local verification only until exact-Head PR CI and integration.

## Product behavior

`SimulationRuntimeSession::set_device_network_online` toggles network membership for a preconfigured Core/Host. It does not stop, destroy, or recreate that Core, and it does not grant trust: identities and trusted public keys still come from the Session's explicit simulation configuration. `set_link` remains the directional link control. Both mutations are rejected once Session shutdown starts.

An offline endpoint is excluded from peer counts; Session-level direct sends from it or to it are rejected. Any in-flight packet is dropped at dispatch if either endpoint is offline or the directed link is down. Frames still queued by an offline Core are consumed in bounded round-robin order and counted as dropped so they cannot leak into a later online period. On rejoin, the existing signed Hello, neighbor lease, and route-discovery behavior rebuilds reachability. Core and Host lifecycle and safe close behavior are unchanged.

No C ABI, Core protocol, or formal requirement/task state changed.

## Verification

Tested from the repository root with strict project C11/C++17 defaults, GCC/G++ 14.2.0, CMake 4.5.1, Linux x86_64, OpenSSL 3.5.7.

- Debug: `cmake --preset bootstrap`; `cmake --build --preset bootstrap --parallel 4`; `ctest --preset bootstrap --output-on-failure` — 51/51 passed.
- ASan+LSan: Debug build with `-fsanitize=address -fno-omit-frame-pointer -fno-sanitize-recover=all`; `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 ctest ...` — 51/51 passed.
- UBSan: Debug build with `-fsanitize=undefined -fno-omit-frame-pointer -fno-sanitize-recover=all`; `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest ...` — 51/51 passed.

Dynamic regressions cover endpoint leave/rejoin, loss of an in-flight frame, flushing a queued stale outgoing frame, neighbor lease expiry, authenticated rediscovery, multihop recovery after relay rejoin, and mutation rejection during shutdown. Existing routing replay, TTL, capacity, pending-stop recovery, remote Capability, and 1/2/10/100 Core tests remain in the full suite.

Raw build and test logs are stored beside this file; `SHA256SUMS` binds those exact bytes. These are local product verification results, not formal M0/M1 or REQ/TC acceptance. macOS remains deferred and is not marked passed.
