#ifndef UIM_TF_PSA_CRYPTO_CONFIG_H
#define UIM_TF_PSA_CRYPTO_CONFIG_H

/* SHA-256 only. UIM supplies exclusive buffers and never requests PSA RNG. */
#define PSA_WANT_ALG_SHA_256 1
#define MBEDTLS_PSA_CRYPTO_C
#define MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG
#define MBEDTLS_PSA_ASSUME_EXCLUSIVE_BUFFERS

#endif
