# Core-only platform preparation results

## Scope

This is the fifth authorized product slice, limited to a standalone C11 Core
build, a minimal host-adapter example, and a fact-based dependency matrix. It
does not claim a production embedded port, a selected MCU, or hardware
validation. Formal GATE, DAG, REQ/TC, M5, and milestone acceptance are unchanged.

## Reproducible Core-only build

The independent CMake entry point is `platforms/core-only/CMakeLists.txt`. It
configures a C-only project, builds the existing `uim_core` static library, and
runs a C adapter smoke program. It does not configure or link the C++17
Simulator, DES, Runtime Host, or Virtual HAL.

The demo exercises the actual Core lifecycle: caller-provided bounded
allocator, caller-supplied `(domain, epoch, monotonic nanoseconds)`, Core
create/init, Runtime open/start/poll, quiesce, stop, Runtime close, and destroy.
On successful close it verifies its allocator has returned to zero live bytes.
Its deterministic clock and libc allocator are demonstration adapters, not
target OS services.

Observed Linux host environment: GCC 14.2, CMake 3.31.10, OpenSSL 3.5.7,
x86_64 Linux. The Core-only CTest result was 1/1, and the executable reported
ABI v1 for Core and Runtime, domain 1/epoch 1, a 6,944-byte allocator high
water, and clean close. The generated CMake cache has no C++ compiler entry;
the target directly depends on `libcrypto` and libc, not the simulator or
`libstdc++`. The system OpenSSL build also brings dynamic `libz` and `libzstd`
transitive dependencies.

## Dependency matrix

| Concern | Linux userland (verified) | Embedded Linux (assessment) | MCU/RTOS (assessment) |
|---|---|---|---|
| Language/runtime | Strict C11 Core; libc | C11 compiler/runtime; libc | C11 compiler and the required C library subset; verify atomics/alignment support on the selected toolchain |
| Allocation | Public allocator callbacks; demo adapter uses `malloc/free` | Replace callbacks with bounded heap/pool as needed | A fixed pool is possible through the same callbacks; OpenSSL's internal allocations are outside Core's allocator budget |
| Time | Host supplies logical monotonic ns plus domain/epoch to Runtime Poll; Core has no OS clock call | Bind to monotonic OS clock/timer and preserve domain/epoch | Bind to RTOS tick/high-resolution timer or hardware timer and define wrap/epoch conversion; no timer driver is present here |
| Network | Core exchanges bounded messages through Runtime C APIs; no socket API in Core | Host/network adapter owns sockets and maps datagrams to the C ABI | RTOS/network adapter must map frames and wake scheduling; no radio/network driver in Core |
| HAL/scheduler | C++ Simulator and Virtual HAL are outside this build | Platform Host supplies time, message movement, and provider work | Board/RTOS layer must provide equivalent polling/wake and device services; this repository has no MCU HAL target |
| Cryptography | Direct OpenSSL EVP Ed25519/SHA-256 and `OPENSSL_cleanse`; linked OpenSSL Crypto | Cross-compiled OpenSSL Crypto is a plausible dependency, to be checked for the target image | No MCU crypto backend/interface is present. A suitable vetted library or a separately approved and reviewed backend boundary is required; do not replace algorithms here |
| Cross-build | Native x86_64 build verified | Requires target sysroot/toolchain and target OpenSSL | No `arm-none-eabi`, AArch64, ARM Linux, RISC-V bare-metal compiler or Clang executable was available in this environment; no cross-compile result is claimed |

## Direct code observations

- Core sources include standard C headers, C11 atomics, and OpenSSL headers;
  source search found no direct POSIX socket, pthread, or OS clock calls.
- Core memory-pool allocations are routed through the per-instance allocator
  and budget. OpenSSL EVP contexts/keys use OpenSSL's own allocation path, so
  those transient allocations are not included in `uim_core` allocator
  accounting.
- Runtime Poll receives time from its caller. The C API supplies the
  host-facing message/provider/completion boundary; simulation routing and DES
  remain in the C++ platform layer.
- The demo does not configure identity and therefore does not validate
  signature operations; the OpenSSL dependency was established by the full
  static library's direct symbol/header use, not by claiming demo crypto tests.

## Limits and follow-up

No cross compiler or target sysroot was available. No embedded Linux image,
MCU, RTOS, hardware timer, network controller, key store, or power analyzer was
used. OpenSSL's allocator is outside the Core budget and its suitability for a
resource-constrained target remains unverified. A portable cryptographic
backend boundary is an open platform architecture item; this slice records the
actual dependency and does not silently introduce a new crypto ABI or weaken
identity security.

The full repository Debug, ASan/LSan, UBSan and C/C++ ABI regressions are
captured in this slice's validation evidence. macOS validation remains deferred
and is not counted as passed.

## Validation evidence

Source-under-test commit: `4a13963c7f706b8ad805310d37599a9dd1fa7fa3`.
After that commit, the full repository CTest suite passed 69/69 in Debug,
ASan+LSan, and UBSan builds. The standalone C-only project configured and built
separately; its CTest smoke passed 1/1 in each of Debug, ASan+LSan, and UBSan,
and the demo reported clean close in all three modes. Existing C/C++ ABI tests
ran in the full repository suite.

Raw build and CTest logs are retained in this directory:

- `core-only-{debug,asan,ubsan}-{build,ctest}.log`
- `full-{debug,asan,ubsan}-{build,ctest}.log`

`SHA256SUMS` covers this report and every retained raw log. The final PR Head
CI remains the integration check for the complete documentation/evidence
commit. macOS was not run and remains deferred.
