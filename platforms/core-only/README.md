# Standalone C11 Core build

This directory configures and runs the production `uim_core` library without
enabling the C++ simulator, DES, or simulation HAL. It demonstrates the current
platform boundary through the public C ABI: the host supplies a bounded
allocator and logical monotonic time, drives `poll`, and performs the normal
quiesce/stop/close sequence.

The demo's clock advances deterministically and its allocator uses the host
libc `malloc`/`free`; replace those two adapters with the target's monotonic
clock and memory pool. The demo is a Linux-hosted adapter example, not an RTOS
port or MCU validation. Its allocator accepts only nonzero alignments no
greater than `max_align_t` that divide that alignment; it rejects requests
that ordinary `malloc` cannot safely satisfy.

```sh
python3 -m pip install -r requirements-bootstrap.txt
cmake -S platforms/core-only -B build/core-only -DCMAKE_BUILD_TYPE=Debug
cmake --build build/core-only --parallel
ctest --test-dir build/core-only --output-on-failure
```

Use the same bootstrap dependency command when selecting the MCU candidate
backend because TF-PSA-Crypto generates its configured headers during build.

The standalone project enables only C11. The default `OPENSSL` backend requires
OpenSSL Crypto (minimum 1.1.1). The `MCU` candidate backend can be selected with
`-DUIM_CRYPTO_BACKEND=MCU`; it uses pinned Monocypher and TF-PSA-Crypto source
dependencies and does not select a target toolchain. Both options preserve the
same public Core ABI. The MCU candidate is host-compiled in WP2-A and is not an
RTOS port or MCU validation. No credential provisioning system, hardware clock,
network driver, or power measurement is selected or claimed.
