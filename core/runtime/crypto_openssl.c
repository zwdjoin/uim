#include "crypto_internal.h"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <string.h>

uim_status_t uim_crypto_identity_init(uim_crypto_identity_context_t *context,
                                      const uint8_t seed[32],
                                      uint8_t public_key[32]) {
  EVP_PKEY *key;
  size_t length = 32U;
  int ok;
  if (context == NULL || seed == NULL || public_key == NULL) return UIM_ERR_INVALID_ARGUMENT;
  memset(context, 0, sizeof(*context));
  memcpy(context->secret_key, seed, 32U);
  key = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, seed, 32U);
  ok = key != NULL &&
       EVP_PKEY_get_raw_public_key(key, public_key, &length) == 1 &&
       length == 32U;
  EVP_PKEY_free(key);
  return ok ? UIM_OK : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

uim_status_t uim_crypto_sign(const uim_crypto_identity_context_t *context,
                             const uint8_t *message, size_t size,
                             uint8_t signature[64]) {
  EVP_PKEY *key = NULL;
  EVP_MD_CTX *md = NULL;
  size_t length = 64U;
  int ok;
  if (context == NULL || (message == NULL && size != 0U) || signature == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  key = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, context->secret_key, 32U);
  if (key != NULL) md = EVP_MD_CTX_new();
  ok = md != NULL && EVP_DigestSignInit(md, NULL, NULL, NULL, key) == 1 &&
       EVP_DigestSign(md, signature, &length, message, size) == 1 && length == 64U;
  EVP_MD_CTX_free(md);
  EVP_PKEY_free(key);
  return ok ? UIM_OK : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

uim_status_t uim_crypto_verify(const uint8_t public_key[32], const uint8_t *message,
                               size_t size,
                               const uint8_t signature[64]) {
  EVP_PKEY *key = NULL;
  EVP_MD_CTX *md = NULL;
  int result = 0;
  if (public_key == NULL || (message == NULL && size != 0U) || signature == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  key = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, NULL, public_key, 32U);
  if (key != NULL) md = EVP_MD_CTX_new();
  if (md != NULL && EVP_DigestVerifyInit(md, NULL, NULL, NULL, key) == 1)
    result = EVP_DigestVerify(md, signature, 64U, message, size);
  EVP_MD_CTX_free(md);
  EVP_PKEY_free(key);
  return result == 1 ? UIM_OK : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

uim_status_t uim_crypto_sha256(const uint8_t *data, size_t size,
                               uint8_t digest[32]) {
  unsigned int length = 0U;
  if ((data == NULL && size != 0U) || digest == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  return EVP_Digest(data, size, digest, &length, EVP_sha256(), NULL) == 1 &&
         length == 32U ? UIM_OK : UIM_ERR_INTERNAL;
}

int uim_crypto_equal32(const uint8_t a[32], const uint8_t b[32]) {
  return a != NULL && b != NULL && CRYPTO_memcmp(a, b, 32U) == 0;
}

void uim_crypto_wipe(void *data, size_t size) {
  if (data != NULL) OPENSSL_cleanse(data, size);
}
