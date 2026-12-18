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
cmake -S platforms/core-only -B build/core-only -DCMAKE_BUILD_TYPE=Debug
cmake --build build/core-only --parallel
ctest --test-dir build/core-only --output-on-failure
```

The standalone project enables only C11. OpenSSL Crypto remains a required
dependency of the current Core implementation (minimum 1.1.1; verified here
with 3.5.7). The Core directly uses OpenSSL EVP Ed25519/SHA-256 and
`OPENSSL_cleanse`; this example does not provide a replacement cryptographic
backend. MCU/RTOS use therefore requires a compatible target library or a
separately reviewed backend boundary. No MCU, credential provisioning system,
hardware clock, network driver, or power measurement is selected or claimed.
