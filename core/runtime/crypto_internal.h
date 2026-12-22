#ifndef UIM_CORE_CRYPTO_INTERNAL_H
#define UIM_CORE_CRYPTO_INTERNAL_H

#include "uim/core.h"
#include "uim/core_identity.h"
#include <stddef.h>
#include <stdint.h>

typedef struct uim_crypto_identity_context {
  uint8_t secret_key[64];
} uim_crypto_identity_context_t;

uim_status_t uim_crypto_identity_init(uim_crypto_identity_context_t *,
                                      const uint8_t seed[32], uint8_t public_key[32]);
uim_status_t uim_crypto_sign(const uim_crypto_identity_context_t *,
                             const uint8_t *, size_t, uint8_t signature[64]);
uim_status_t uim_crypto_verify(const uint8_t public_key[32],
                               const uint8_t *, size_t,
                               const uint8_t signature[64]);
uim_status_t uim_crypto_sha256(const uint8_t *, size_t, uint8_t digest[32]);
int uim_crypto_equal32(const uint8_t a[32], const uint8_t b[32]);
void uim_crypto_wipe(void *, size_t);

#endif
