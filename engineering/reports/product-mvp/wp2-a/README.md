# WP2-A Crypto Backend

Status: implementation and local verification in progress. This is not a formal
REQ/TC/DAG/Gate or M0/M1 acceptance update.

## Authorized scope

The implementation follows UIM Issue #105, maintainer approval comment
`7947219109`: internal compile-time backend selection, Host OpenSSL EVP,
candidate MCU Monocypher RFC 8032 Ed25519 plus TF-PSA-Crypto SHA-256, identity
context lifecycle and wipe, backend-specific CMake isolation, vectors,
compatibility, error and regression tests. Public C ABI, wire format, signing
preimage and authentication failure semantics are unchanged. MCU deployment,
cross compilation, Renode, real hardware, production key management and
resource measurements remain out of scope.

## Dependency provenance

| Dependency | Version | Source commit | Selected license |
| --- | --- | --- | --- |
| Monocypher | 4.0.3 | `ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f` | BSD-2-Clause |
| TF-PSA-Crypto | 1.1.2 | `6315e1554bc28fddeb1d8ef7646fc06a5da6aa8e` | Apache-2.0 |
| mbedtls-framework (TF-PSA submodule) | source pinned by TF-PSA commit | `ced31491c5ec907a6be533512f19dc1779230ac1` | see upstream framework license |

The CMake FetchContent entries use immutable commit IDs. License texts are
archived in `third_party/licenses/`. TF-PSA-Crypto is configured for SHA-256
only, exclusive buffers, external RNG mode and no persistent key storage. UIM
does not request PSA random bytes; its required external RNG callback returns
`PSA_ERROR_NOT_SUPPORTED` so any future random request fails closed. The
configuration lets PSA initialization and SHA-256 avoid hidden buffer copies
and RNG setup allocations. This is source/configuration evidence, not a
target-MCU heap or resource measurement.

## Verification evidence

The following local runs used GCC 14.2.0, CMake 3.31, Debian 13 x86_64. MCU
backend tests ran on the host architecture; they validate the candidate
backend and link isolation, not a 32-bit MCU toolchain or device.

| Configuration | Result |
| --- | --- |
| Host OpenSSL Debug full build + CTest | 70/70 passed |
| MCU candidate Debug Core/bootstrap + CTest, local sources at pinned commits | 35/35 passed |
| MCU candidate Release build + CTest, dependencies fetched by pinned CMake commits | 35/35 passed |
| Host OpenSSL ASan/LSan full CTest | 70/70 passed |
| MCU candidate ASan/LSan Core/bootstrap CTest | 35/35 passed |
| Host OpenSSL UBSan full CTest | 70/70 passed |
| MCU candidate UBSan Core/bootstrap CTest | 35/35 passed |
| Standalone Core OpenSSL adapter smoke | 1/1 passed |
| Standalone Core MCU candidate adapter smoke | 1/1 passed |

Both backends pass RFC 8032 Ed25519 vector 1, SHA-256 `abc`, a fixed UIM
compatibility signature vector, and tampered-signature rejection. Core Identity
Manager tests run under each backend. MCU builds omit Host Simulator targets and
do not call `find_package(OpenSSL)`; WP2-A final verification also checks the
linked executable for OpenSSL symbols/libraries. On Linux/GNU, the MCU crypto
vector test also wraps `malloc`, `calloc` and `realloc` and asserts no allocation
during PSA initialization, signing, verification, hashing and wipe operations.
This is a host linker guard for that tested path, not a target-wide heap proof.

The backend candidate was compiled with the host GCC, not ARM GCC. No MCU RAM,
Flash, Stack, timing, atomic behavior or hardware evidence is claimed here.

## Security/lifecycle notes

- Host context holds a copy of the 32-byte configured seed and wipes its
  embedded context on all Identity Manager close/failure paths.
- MCU context holds the Monocypher 64-byte secret-key representation. The
  temporary seed copy is wiped immediately after key derivation; manager
  context is wiped on close/failure.
- Neither backend changes the existing simulation/test-only seed meaning.
- Ed25519 verification rejects altered signatures; existing Identity replay,
  authentication and lifecycle tests remain part of both backend test sets.
- The PSA profile does not provide random generation or key storage. No
  production key management is introduced.
- The PSA profile has no threading backend configured. Its current call path
  relies on externally serialized Core calls; concurrent independent first use
  from multiple host threads has not been validated and is not claimed.

The strict whole-project `-Werror -pedantic` experiment did not pass: it exposed
pre-existing unused-function warnings in `provider_registry.c` and
`identity.c`, plus a zero-length-array pedantic diagnostic in the pinned
TF-PSA-Crypto public header. No such warning points to the new backend sources;
the project default build and sanitizer matrices pass. No unrelated cleanup was
made to hide those baseline diagnostics.
