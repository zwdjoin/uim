#include "crypto_internal.h"

#include "monocypher-ed25519.h"
#include "monocypher.h"

#include <psa/crypto.h>
#include <psa/crypto_extra.h>

#include <string.h>

/* This profile uses PSA for deterministic SHA-256 only and fails closed if a
 * future caller asks TF-PSA-Crypto to provide random bytes. */
psa_status_t mbedtls_psa_external_get_random(
    mbedtls_psa_external_random_context_t *context, uint8_t *output,
    size_t output_size, size_t *output_length) {
  (void)context;
  (void)output;
  (void)output_size;
  if (output_length != NULL) *output_length = 0U;
  return PSA_ERROR_NOT_SUPPORTED;
}

uim_status_t uim_crypto_identity_init(uim_crypto_identity_context_t *context,
                                      const uint8_t seed[32],
                                      uint8_t public_key[32]) {
  uint8_t temporary[32];
  if (context == NULL || seed == NULL || public_key == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  memcpy(temporary, seed, sizeof(temporary));
  crypto_ed25519_key_pair(context->secret_key, public_key, temporary);
  crypto_wipe(temporary, sizeof(temporary));
  return UIM_OK;
}

uim_status_t uim_crypto_sign(const uim_crypto_identity_context_t *context,
                             const uint8_t *message, size_t size,
                             uint8_t signature[64]) {
  if (context == NULL || (message == NULL && size != 0U) || signature == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  crypto_ed25519_sign(signature, context->secret_key, message, size);
  return UIM_OK;
}

uim_status_t uim_crypto_verify(const uint8_t public_key[32], const uint8_t *message,
                               size_t size,
                               const uint8_t signature[64]) {
  if (public_key == NULL || (message == NULL && size != 0U) || signature == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  return crypto_ed25519_check(signature, public_key, message, size) == 0
             ? UIM_OK
             : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

uim_status_t uim_crypto_sha256(const uint8_t *data, size_t size,
                               uint8_t digest[32]) {
  psa_status_t status;
  size_t length = 0U;
  if ((data == NULL && size != 0U) || digest == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  status = psa_crypto_init();
  if (status != PSA_SUCCESS) return UIM_ERR_INTERNAL;
  status = psa_hash_compute(PSA_ALG_SHA_256, data, size, digest, 32U, &length);
  return status == PSA_SUCCESS && length == 32U ? UIM_OK : UIM_ERR_INTERNAL;
}

int uim_crypto_equal32(const uint8_t a[32], const uint8_t b[32]) {
  return a != NULL && b != NULL && crypto_verify32(a, b) == 0;
}

void uim_crypto_wipe(void *data, size_t size) {
  if (data != NULL) crypto_wipe(data, size);
}
