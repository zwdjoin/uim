#include "crypto_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(UIM_TEST_CRYPTO_HEAP_GUARD)
static size_t crypto_allocation_calls;
static int track_crypto_allocations;
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);

void *__wrap_malloc(size_t size) {
  if (track_crypto_allocations) ++crypto_allocation_calls;
  return __real_malloc(size);
}
void *__wrap_calloc(size_t count, size_t size) {
  if (track_crypto_allocations) ++crypto_allocation_calls;
  return __real_calloc(count, size);
}
void *__wrap_realloc(void *pointer, size_t size) {
  if (track_crypto_allocations) ++crypto_allocation_calls;
  return __real_realloc(pointer, size);
}
#endif

static int from_hex(const char *text, uint8_t *out, size_t capacity) {
  size_t i;
  for (i = 0U; text[i] != '\0'; i += 2U) {
    unsigned value;
    if (i / 2U >= capacity || sscanf(text + i, "%2x", &value) != 1) return 0;
    out[i / 2U] = (uint8_t)value;
  }
  return (i / 2U) == capacity;
}

int main(void) {
  static const char seed_hex[] = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
  static const char public_hex[] = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
  static const char signature_hex[] = "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
                                     "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b";
  static const char compatibility_signature_hex[] =
      "e29b56d321eb11e9d63da16c5ccf2146afca465271923ecdbc197f8a0a8a7846"
      "67285bd14bb2acdd8129418a5e7b60ff08849d37989409a791dd968ef1473808";
  static const char sha_hex[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
  uim_crypto_identity_context_t context;
  uint8_t seed[32], public_key[32], expected_public[32];
  uint8_t signature[64], expected_signature[64], compatibility_signature[64];
  uint8_t digest[32], expected_digest[32];
  uint8_t altered[64];
  int ok = from_hex(seed_hex, seed, sizeof(seed)) &&
      from_hex(public_hex, expected_public, sizeof(expected_public)) &&
      from_hex(signature_hex, expected_signature, sizeof(expected_signature)) &&
      from_hex(compatibility_signature_hex, compatibility_signature,
               sizeof(compatibility_signature)) &&
      from_hex(sha_hex, expected_digest, sizeof(expected_digest));
  if (!ok) return 1;
#if defined(UIM_TEST_CRYPTO_HEAP_GUARD)
  track_crypto_allocations = 1;
#endif
  ok = uim_crypto_identity_init(&context, seed, public_key) == UIM_OK &&
       memcmp(public_key, expected_public, sizeof(public_key)) == 0 &&
       uim_crypto_sign(&context, NULL, 0U, signature) == UIM_OK &&
       memcmp(signature, expected_signature, sizeof(signature)) == 0 &&
       uim_crypto_verify(public_key, NULL, 0U, signature) == UIM_OK &&
       uim_crypto_sign(&context, (const uint8_t *)"UIM MCU backend compatibility",
                       sizeof("UIM MCU backend compatibility") - 1U, signature) == UIM_OK &&
       memcmp(signature, compatibility_signature, sizeof(signature)) == 0 &&
       uim_crypto_sha256((const uint8_t *)"abc", 3U, digest) == UIM_OK &&
       memcmp(digest, expected_digest, sizeof(digest)) == 0;
  memcpy(altered, signature, sizeof(altered));
  altered[0] ^= 1U;
  ok = ok && uim_crypto_verify(public_key, NULL, 0U, altered) ==
       UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  uim_crypto_wipe(&context, sizeof(context));
  ok = ok && memcmp(&context, (uint8_t[sizeof(context)]){0}, sizeof(context)) == 0;
#if defined(UIM_TEST_CRYPTO_HEAP_GUARD)
  track_crypto_allocations = 0;
  ok = ok && crypto_allocation_calls == 0U;
#endif
  return ok ? 0 : 1;
}
