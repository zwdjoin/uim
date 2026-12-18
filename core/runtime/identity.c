#include "identity_internal.h"

#include "core_runtime_internal.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>

#include <limits.h>
#include <stdint.h>
#include <string.h>

#define IDENTITY_ENVELOPE_HEADER 32U
#define IDENTITY_ENVELOPE_OVERHEAD \
  (IDENTITY_ENVELOPE_HEADER + UIM_CORE_IDENTITY_SIGNATURE_BYTES)
#define IDENTITY_WINDOW_BITS 64U

typedef struct identity_peer {
  struct identity_peer *next;
  uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t public_key[UIM_CORE_IDENTITY_PUBLIC_KEY_BYTES];
  uint64_t session_generation;
  uint64_t highest_sequence;
  uint64_t replay_window;
  uint64_t transport_address;
  uint64_t expires_at_ns;
  unsigned char has_session;
  unsigned char active_neighbor;
} identity_peer_t;

struct uim_core_identity_manager {
  uim_pool_t *manager_pool;
  uim_pool_t *peer_pool;
  uim_core_runtime_t *owner;
  identity_peer_t *peers;
  size_t peer_count;
  size_t max_neighbors;
  uint8_t local_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t private_seed[UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES];
  uint64_t local_address;
  uint64_t local_session_generation;
  uint64_t hello_interval_ns;
  uint64_t neighbor_lease_ns;
  uint64_t next_hello_ns;
  uint64_t last_now_ns;
  unsigned char has_now;
};

static const unsigned char kSigningDomain[16] = {
    'U', 'I', 'M', '-', 'A', 'U', 'T', 'H', '-', 'M', 'S', 'G', '-', 'v', '1', 0};

static int all_zero(const uint8_t *bytes, size_t size) {
  size_t i;
  unsigned char value = 0U;
  for (i = 0U; i < size; ++i) value |= bytes[i];
  return value == 0U;
}

static int zeros64(const uint64_t *values, size_t count) {
  size_t i;
  for (i = 0U; i < count; ++i)
    if (values[i] != 0U) return 0;
  return 1;
}

static void write_u16(unsigned char *out, uint16_t value) {
  out[0] = (unsigned char)(value >> 8U);
  out[1] = (unsigned char)value;
}

static void write_u32(unsigned char *out, uint32_t value) {
  out[0] = (unsigned char)(value >> 24U);
  out[1] = (unsigned char)(value >> 16U);
  out[2] = (unsigned char)(value >> 8U);
  out[3] = (unsigned char)value;
}

static void write_u64(unsigned char *out, uint64_t value) {
  size_t i;
  for (i = 0U; i < 8U; ++i)
    out[i] = (unsigned char)(value >> (56U - 8U * (unsigned int)i));
}

static uint16_t read_u16(const unsigned char *in) {
  return (uint16_t)(((uint16_t)in[0] << 8U) | (uint16_t)in[1]);
}

static uint32_t read_u32(const unsigned char *in) {
  return ((uint32_t)in[0] << 24U) | ((uint32_t)in[1] << 16U) |
         ((uint32_t)in[2] << 8U) | (uint32_t)in[3];
}

static uint64_t read_u64(const unsigned char *in) {
  uint64_t value = 0U;
  size_t i;
  for (i = 0U; i < 8U; ++i) value = (value << 8U) | in[i];
  return value;
}

static uim_status_t map_pool(uim_status_t status) {
  if (status == UIM_ERR_BUDGET_EXCEEDED || status == UIM_ERR_OUT_OF_MEMORY ||
      status == UIM_ERR_INVALID_ARGUMENT || status == UIM_ERR_BUSY)
    return status;
  return status == UIM_OK ? UIM_OK : UIM_ERR_INTERNAL;
}

static identity_peer_t *find_peer(uim_core_identity_manager_t *manager,
                                  const uint8_t id[16]) {
  identity_peer_t *peer;
  for (peer = manager->peers; peer != NULL; peer = peer->next)
    if (memcmp(peer->device_id, id, UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0)
      return peer;
  return NULL;
}

static uim_status_t derive_public_key(
    const uint8_t seed[UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES], uint8_t out[32]) {
  EVP_PKEY *key = EVP_PKEY_new_raw_private_key(
      EVP_PKEY_ED25519, NULL, seed, UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES);
  size_t size = UIM_CORE_IDENTITY_PUBLIC_KEY_BYTES;
  const int ok = key != NULL && EVP_PKEY_get_raw_public_key(key, out, &size) == 1 &&
                 size == UIM_CORE_IDENTITY_PUBLIC_KEY_BYTES;
  EVP_PKEY_free(key);
  return ok ? UIM_OK : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

static uim_status_t sign_preimage(const uint8_t seed[32],
                                  const unsigned char *input, size_t input_size,
                                  unsigned char signature[64]) {
  EVP_PKEY *key = NULL;
  EVP_MD_CTX *context = NULL;
  size_t signature_size = UIM_CORE_IDENTITY_SIGNATURE_BYTES;
  int ok = 0;
  key = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, seed, 32U);
  if (key != NULL) context = EVP_MD_CTX_new();
  if (context != NULL && EVP_DigestSignInit(context, NULL, NULL, NULL, key) == 1 &&
      EVP_DigestSign(context, signature, &signature_size, input, input_size) == 1 &&
      signature_size == UIM_CORE_IDENTITY_SIGNATURE_BYTES)
    ok = 1;
  EVP_MD_CTX_free(context);
  EVP_PKEY_free(key);
  return ok ? UIM_OK : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

static uim_status_t verify_preimage(const uint8_t public_key[32],
                                    const unsigned char *input,
                                    size_t input_size,
                                    const unsigned char signature[64]) {
  EVP_PKEY *key = NULL;
  EVP_MD_CTX *context = NULL;
  int result = 0;
  key = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, NULL, public_key, 32U);
  if (key != NULL) context = EVP_MD_CTX_new();
  if (context != NULL && EVP_DigestVerifyInit(context, NULL, NULL, NULL, key) == 1)
    result = EVP_DigestVerify(context, signature, 64U, input, input_size);
  EVP_MD_CTX_free(context);
  EVP_PKEY_free(key);
  return result == 1 ? UIM_OK : UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
}

static size_t make_preimage(uint64_t source, uint64_t destination,
                            uint64_t generation, uint64_t sequence,
                            const unsigned char *envelope, size_t body_size,
                            unsigned char *out) {
  size_t offset = 0U;
  memcpy(out + offset, kSigningDomain, sizeof(kSigningDomain));
  offset += sizeof(kSigningDomain);
  write_u64(out + offset, source); offset += 8U;
  write_u64(out + offset, destination); offset += 8U;
  write_u64(out + offset, generation); offset += 8U;
  write_u64(out + offset, sequence); offset += 8U;
  memcpy(out + offset, envelope, IDENTITY_ENVELOPE_HEADER);
  offset += IDENTITY_ENVELOPE_HEADER;
  if (body_size != 0U) memcpy(out + offset, envelope + IDENTITY_ENVELOPE_HEADER,
                              body_size);
  return offset + body_size;
}

uint32_t uim_core_identity_abi_version(void) {
  return UIM_CORE_IDENTITY_ABI_VERSION_1;
}

uim_status_t uim_identity_open(uim_core_runtime_t *runtime,
                               const uim_core_identity_config_v1_t *config,
                               const uim_identity_trusted_device_v1_t *trusted,
                               size_t trusted_count,
                               uim_core_identity_manager_t **out) {
  uim_core_identity_manager_t *manager = NULL;
  uim_pool_t *manager_pool = NULL;
  uim_pool_t *peer_pool = NULL;
  uim_pool_config_t pool_config;
  uim_core_state_t state;
  uint8_t local_public[32];
  size_t i;
  uim_status_t status;
  if (runtime == NULL || config == NULL || out == NULL || *out != NULL ||
      (trusted_count != 0U && trusted == NULL))
    return UIM_ERR_INVALID_ARGUMENT;
  if (config->struct_size != sizeof(*config) ||
      config->abi_version != UIM_CORE_IDENTITY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(config->reserved, 2U) ||
      all_zero(config->local_device_id, sizeof(config->local_device_id)) ||
      all_zero(config->local_private_seed, sizeof(config->local_private_seed)) ||
      config->max_neighbors > trusted_count ||
      trusted_count > UIM_CORE_IDENTITY_MAX_TRUSTED_DEVICES_V1 ||
      config->hello_interval_ns == 0U ||
      config->neighbor_lease_ns < config->hello_interval_ns ||
      runtime->message_max_payload <
          UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1 ||
      (trusted_count == 0U && config->max_neighbors != 0U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (runtime->identity != NULL || !runtime->messaging_configured ||
      runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (uim_core_get_state(runtime->core, &state) != UIM_OK ||
      state != UIM_STATE_READY)
    return UIM_ERR_INVALID_STATE;
  status = derive_public_key(config->local_private_seed, local_public);
  if (status != UIM_OK) return status;

  pool_config.capacity = 1U;
  pool_config.object_size = sizeof(*manager);
  pool_config.alignment = _Alignof(uim_core_identity_manager_t);
  status = map_pool(uim_pool_open(runtime->core, &pool_config, &manager_pool));
  if (status != UIM_OK) return status;
  status = map_pool(uim_pool_take(manager_pool, (void **)&manager));
  if (status != UIM_OK) {
    (void)uim_pool_close(&manager_pool);
    return status;
  }
  memset(manager, 0, sizeof(*manager));
  manager->manager_pool = manager_pool;
  manager->owner = runtime;
  manager->peer_count = trusted_count;
  manager->max_neighbors = (size_t)config->max_neighbors;
  manager->local_address = runtime->message_local_address;
  manager->local_session_generation = runtime->message_session_generation;
  manager->hello_interval_ns = config->hello_interval_ns;
  manager->neighbor_lease_ns = config->neighbor_lease_ns;
  memcpy(manager->local_device_id, config->local_device_id,
         sizeof(manager->local_device_id));
  memcpy(manager->private_seed, config->local_private_seed,
         sizeof(manager->private_seed));

  if (trusted_count != 0U) {
    pool_config.capacity = trusted_count;
    pool_config.object_size = sizeof(identity_peer_t);
    pool_config.alignment = _Alignof(identity_peer_t);
    status = map_pool(uim_pool_open(runtime->core, &pool_config, &peer_pool));
    if (status != UIM_OK) goto fail;
    manager->peer_pool = peer_pool;
    for (i = 0U; i < trusted_count; ++i) {
      identity_peer_t *peer = NULL;
      size_t prior;
      if (all_zero(trusted[i].device_id, sizeof(trusted[i].device_id)) ||
          all_zero(trusted[i].public_key, sizeof(trusted[i].public_key)) ||
          !zeros64(trusted[i].reserved, 2U) ||
          memcmp(trusted[i].device_id, config->local_device_id, 16U) == 0 ||
          memcmp(trusted[i].public_key, local_public, 32U) == 0) {
        status = UIM_ERR_INVALID_ARGUMENT;
        goto fail;
      }
      for (prior = 0U; prior < i; ++prior)
        if (memcmp(trusted[prior].device_id, trusted[i].device_id, 16U) == 0 ||
            memcmp(trusted[prior].public_key, trusted[i].public_key, 32U) == 0) {
          status = UIM_ERR_INVALID_ARGUMENT;
          goto fail;
        }
      status = map_pool(uim_pool_take(peer_pool, (void **)&peer));
      if (status != UIM_OK) goto fail;
      memset(peer, 0, sizeof(*peer));
      memcpy(peer->device_id, trusted[i].device_id, 16U);
      memcpy(peer->public_key, trusted[i].public_key, 32U);
      peer->next = manager->peers;
      manager->peers = peer;
    }
  }
  OPENSSL_cleanse(local_public, sizeof(local_public));
  *out = manager;
  return UIM_OK;

fail:
  OPENSSL_cleanse(local_public, sizeof(local_public));
  if (peer_pool != NULL) {
    identity_peer_t *peer = manager->peers;
    while (peer != NULL) {
      identity_peer_t *next = peer->next;
      OPENSSL_cleanse(peer, sizeof(*peer));
      (void)uim_pool_release(peer_pool, (void **)&peer);
      peer = next;
    }
    (void)uim_pool_close(&peer_pool);
    manager->peer_pool = NULL;
  }
  OPENSSL_cleanse(manager->private_seed, sizeof(manager->private_seed));
  (void)uim_pool_release(manager_pool, (void **)&manager);
  (void)uim_pool_close(&manager_pool);
  return status;
}

uim_status_t uim_identity_close(uim_core_identity_manager_t **inout) {
  uim_core_identity_manager_t *manager;
  if (inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  manager = *inout;
  if (manager == NULL) return UIM_OK;
  if (manager->peer_pool != NULL) {
    identity_peer_t *peer = manager->peers;
    while (peer != NULL) {
      identity_peer_t *next = peer->next;
      OPENSSL_cleanse(peer, sizeof(*peer));
      if (uim_pool_release(manager->peer_pool, (void **)&peer) != UIM_OK)
        return UIM_ERR_INTERNAL;
      peer = next;
    }
    manager->peers = NULL;
    if (uim_pool_close(&manager->peer_pool) != UIM_OK)
      return UIM_ERR_INTERNAL;
  }
  OPENSSL_cleanse(manager->private_seed, sizeof(manager->private_seed));
  {
    uim_pool_t *pool = manager->manager_pool;
    if (uim_pool_release(pool, (void **)&manager) != UIM_OK)
      return UIM_ERR_INTERNAL;
    if (uim_pool_close(&pool) != UIM_OK)
      return UIM_ERR_INTERNAL;
  }
  *inout = NULL;
  return UIM_OK;
}

int uim_identity_is_configured(const uim_core_identity_manager_t *manager) {
  return manager != NULL;
}

uim_status_t uim_identity_sign(
    const uim_core_identity_manager_t *manager, uint64_t source,
    uint64_t destination, uint64_t generation, uint64_t sequence,
    uint32_t message_type, const void *payload, size_t payload_size,
    unsigned char *out, size_t capacity, size_t *out_size) {
  unsigned char envelope[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  unsigned char preimage[sizeof(kSigningDomain) + 32U +
                        UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  size_t total;
  size_t preimage_size;
  uim_status_t status;
  if (manager == NULL || out == NULL || out_size == NULL || source == 0U ||
      destination == 0U || generation != manager->local_session_generation ||
      sequence == 0U || message_type == 0U ||
      message_type == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
      (payload_size != 0U && payload == NULL) ||
      payload_size > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1 -
                         IDENTITY_ENVELOPE_OVERHEAD ||
      payload_size > UINT32_MAX)
    return UIM_ERR_INVALID_ARGUMENT;
  total = IDENTITY_ENVELOPE_OVERHEAD + payload_size;
  if (capacity < total) return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  memset(envelope, 0, IDENTITY_ENVELOPE_HEADER);
  envelope[0] = (unsigned char)'U';
  envelope[1] = (unsigned char)'I';
  envelope[2] = (unsigned char)'A';
  envelope[3] = (unsigned char)'1';
  write_u16(envelope + 4U, 1U);
  memcpy(envelope + 8U, manager->local_device_id, 16U);
  write_u32(envelope + 24U, message_type);
  write_u32(envelope + 28U, (uint32_t)payload_size);
  if (payload_size != 0U)
    memcpy(envelope + IDENTITY_ENVELOPE_HEADER, payload, payload_size);
  preimage_size = make_preimage(source, destination, generation, sequence,
                                envelope, payload_size, preimage);
  status = sign_preimage(manager->private_seed, preimage, preimage_size,
                         envelope + IDENTITY_ENVELOPE_HEADER + payload_size);
  OPENSSL_cleanse(preimage, sizeof(preimage));
  if (status != UIM_OK) {
    OPENSSL_cleanse(envelope, sizeof(envelope));
    return status;
  }
  memcpy(out, envelope, total);
  *out_size = total;
  OPENSSL_cleanse(envelope, sizeof(envelope));
  return UIM_OK;
}

static uim_status_t replay_candidate(const identity_peer_t *peer,
                                     uint64_t generation, uint64_t sequence,
                                     uim_identity_acceptance_t *candidate) {
  uint64_t high;
  uint64_t window;
  if (!peer->has_session || generation > peer->session_generation) {
    high = sequence;
    window = UINT64_C(1);
  } else if (generation < peer->session_generation) {
    return UIM_CORE_IDENTITY_ERR_REPLAY;
  } else if (sequence > peer->highest_sequence) {
    const uint64_t shift = sequence - peer->highest_sequence;
    window = shift >= IDENTITY_WINDOW_BITS
                 ? UINT64_C(1)
                 : (peer->replay_window << shift) | UINT64_C(1);
    high = sequence;
  } else {
    const uint64_t offset = peer->highest_sequence - sequence;
    if (offset >= IDENTITY_WINDOW_BITS ||
        (peer->replay_window & (UINT64_C(1) << offset)) != 0U)
      return UIM_CORE_IDENTITY_ERR_REPLAY;
    high = peer->highest_sequence;
    window = peer->replay_window | (UINT64_C(1) << offset);
  }
  candidate->session_generation = generation;
  candidate->highest_sequence = high;
  candidate->replay_window = window;
  candidate->has_session = 1U;
  return UIM_OK;
}

uim_status_t uim_identity_unpack(const unsigned char *envelope,
                                 size_t envelope_size,
                                 uim_identity_message_info_t *out_info) {
  uim_identity_message_info_t info;
  uint32_t payload_size;
  if (envelope == NULL || out_info == NULL ||
      envelope_size < IDENTITY_ENVELOPE_OVERHEAD ||
      envelope_size > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (memcmp(envelope, "UIA1", 4U) != 0 || read_u16(envelope + 4U) != 1U ||
      read_u16(envelope + 6U) != 0U)
    return UIM_ERR_ABI_MISMATCH;
  payload_size = read_u32(envelope + 28U);
  if (read_u32(envelope + 24U) == 0U ||
      read_u32(envelope + 24U) == UIM_CORE_MESSAGE_TYPE_AUTH_ENVELOPE_V1 ||
      (size_t)payload_size != envelope_size - IDENTITY_ENVELOPE_OVERHEAD ||
      all_zero(envelope + 8U, 16U))
    return UIM_ERR_INVALID_ARGUMENT;
  memset(&info, 0, sizeof(info));
  info.message_type = read_u32(envelope + 24U);
  memcpy(info.source_device_id, envelope + 8U, 16U);
  info.payload = envelope + IDENTITY_ENVELOPE_HEADER;
  info.payload_size = payload_size;
  *out_info = info;
  return UIM_OK;
}

uim_status_t uim_identity_verify(
    uim_core_identity_manager_t *manager, uint64_t source,
    uint64_t destination, uint64_t generation, uint64_t sequence,
    const unsigned char *envelope, size_t envelope_size, uint64_t local_address,
    uint64_t now_ns, uim_identity_message_info_t *out_info,
    uim_identity_acceptance_t *out_acceptance) {
  unsigned char preimage[sizeof(kSigningDomain) + 32U +
                        UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  uim_identity_message_info_t info;
  uim_identity_acceptance_t candidate;
  identity_peer_t *peer;
  uint32_t message_type;
  uint32_t payload_size;
  size_t preimage_size;
  uim_status_t status;
  uint64_t active_count = 0U;
  if (manager == NULL || envelope == NULL || out_info == NULL ||
      out_acceptance == NULL || source == 0U || destination == 0U ||
      generation == 0U || sequence == 0U ||
      envelope_size < IDENTITY_ENVELOPE_OVERHEAD ||
      envelope_size > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (manager->has_now && now_ns < manager->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  status = uim_identity_unpack(envelope, envelope_size, &info);
  if (status != UIM_OK) return status;
  message_type = info.message_type;
  payload_size = (uint32_t)info.payload_size;
  if (memcmp(info.source_device_id, manager->local_device_id, 16U) == 0)
    return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  peer = find_peer(manager, info.source_device_id);
  if (peer == NULL) return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  preimage_size = make_preimage(source, destination, generation, sequence,
                                envelope, payload_size, preimage);
  status = verify_preimage(peer->public_key, preimage, preimage_size,
                           envelope + IDENTITY_ENVELOPE_HEADER + payload_size);
  OPENSSL_cleanse(preimage, sizeof(preimage));
  if (status != UIM_OK) return status;

  memset(&candidate, 0, sizeof(candidate));
  candidate.peer = peer;
  candidate.transport_address = source;
  candidate.accepted_at_ns = now_ns;
  if (message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1) {
    uint64_t expiry;
    if (destination != UIM_CORE_MESSAGE_BROADCAST_ADDRESS || payload_size != 0U)
      return UIM_ERR_INVALID_ARGUMENT;
    if (manager->neighbor_lease_ns > UINT64_MAX - now_ns)
      return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
    expiry = now_ns + manager->neighbor_lease_ns;
    {
      const identity_peer_t *other;
      for (other = manager->peers; other != NULL; other = other->next) {
        if (other == peer) continue;
        if (other->active_neighbor && other->expires_at_ns > now_ns) {
          ++active_count;
          if (other->transport_address == source)
            return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
        }
      }
    }
    if (!peer->active_neighbor && active_count >= manager->max_neighbors)
      return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
    candidate.active_neighbor = 1U;
    candidate.expires_at_ns = expiry;
    candidate.is_hello = 1U;
  } else {
    if (destination != local_address || !peer->active_neighbor ||
        peer->transport_address != source ||
        peer->expires_at_ns <= now_ns ||
        peer->session_generation != generation)
      return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
    candidate.active_neighbor = 1U;
    candidate.transport_address = peer->transport_address;
    candidate.expires_at_ns = peer->expires_at_ns;
  }
  status = replay_candidate(peer, generation, sequence, &candidate);
  if (status != UIM_OK) return status;
  *out_info = info;
  *out_acceptance = candidate;
  return UIM_OK;
}

uim_status_t uim_identity_verify_origin(
    uim_core_identity_manager_t *manager, uint64_t source,
    uint64_t destination, uint64_t generation, uint64_t sequence,
    const unsigned char *envelope, size_t envelope_size, uint64_t now_ns,
    uim_identity_message_info_t *out_info,
    uim_identity_acceptance_t *out_acceptance) {
  unsigned char preimage[sizeof(kSigningDomain) + 32U +
                        UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  uim_identity_message_info_t info;
  uim_identity_acceptance_t candidate;
  identity_peer_t *peer;
  size_t preimage_size;
  uim_status_t status;
  if (manager == NULL || envelope == NULL || out_info == NULL ||
      out_acceptance == NULL || source == 0U || destination == 0U ||
      generation == 0U || sequence == 0U ||
      envelope_size < IDENTITY_ENVELOPE_OVERHEAD ||
      envelope_size > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (manager->has_now && now_ns < manager->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  status = uim_identity_unpack(envelope, envelope_size, &info);
  if (status != UIM_OK) return status;
  if (info.message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 ||
      memcmp(info.source_device_id, manager->local_device_id, 16U) == 0)
    return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  peer = find_peer(manager, info.source_device_id);
  if (peer == NULL) return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  if (peer->active_neighbor && peer->expires_at_ns > now_ns &&
      peer->transport_address != source)
    return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  preimage_size = make_preimage(source, destination, generation, sequence,
                                envelope, info.payload_size, preimage);
  status = verify_preimage(peer->public_key, preimage, preimage_size,
                           envelope + IDENTITY_ENVELOPE_HEADER +
                               info.payload_size);
  OPENSSL_cleanse(preimage, sizeof(preimage));
  if (status != UIM_OK) return status;
  memset(&candidate, 0, sizeof(candidate));
  candidate.peer = peer;
  candidate.transport_address = source;
  candidate.accepted_at_ns = now_ns;
  status = replay_candidate(peer, generation, sequence, &candidate);
  if (status != UIM_OK) return status;
  *out_info = info;
  *out_acceptance = candidate;
  return UIM_OK;
}

uim_status_t uim_identity_verify_origin_retransmission(
    uim_core_identity_manager_t *manager, uint64_t source,
    uint64_t destination, uint64_t generation, uint64_t sequence,
    const unsigned char *envelope, size_t envelope_size, uint64_t now_ns,
    uim_identity_message_info_t *out_info) {
  unsigned char preimage[sizeof(kSigningDomain) + 32U +
                        UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  uim_identity_message_info_t info;
  identity_peer_t *peer;
  size_t preimage_size;
  uim_status_t status;
  if (manager == NULL || envelope == NULL || out_info == NULL || source == 0U ||
      destination == 0U || generation == 0U || sequence == 0U ||
      envelope_size < IDENTITY_ENVELOPE_OVERHEAD ||
      envelope_size > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)
    return UIM_ERR_INVALID_ARGUMENT;
  if (manager->has_now && now_ns < manager->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  status = uim_identity_unpack(envelope, envelope_size, &info);
  if (status != UIM_OK) return status;
  if (info.message_type == UIM_CORE_MESSAGE_TYPE_IDENTITY_HELLO_V1 ||
      memcmp(info.source_device_id, manager->local_device_id, 16U) == 0)
    return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  peer = find_peer(manager, info.source_device_id);
  if (peer == NULL) return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  if (peer->active_neighbor && peer->expires_at_ns > now_ns &&
      peer->transport_address != source)
    return UIM_CORE_IDENTITY_ERR_AUTHENTICATION;
  preimage_size = make_preimage(source, destination, generation, sequence,
                                envelope, info.payload_size, preimage);
  status = verify_preimage(peer->public_key, preimage, preimage_size,
                           envelope + IDENTITY_ENVELOPE_HEADER +
                               info.payload_size);
  OPENSSL_cleanse(preimage, sizeof(preimage));
  if (status != UIM_OK) return status;
  *out_info = info;
  return UIM_OK;
}

void uim_identity_commit(uim_core_identity_manager_t *manager,
                         const uim_identity_acceptance_t *acceptance) {
  identity_peer_t *peer;
  uint64_t accepted_at;
  if (manager == NULL || acceptance == NULL) return;
  peer = (identity_peer_t *)acceptance->peer;
  if (peer == NULL) return;
  if (!peer->has_session ||
      acceptance->session_generation > peer->session_generation) {
    peer->session_generation = acceptance->session_generation;
    peer->highest_sequence = acceptance->highest_sequence;
    peer->replay_window = acceptance->replay_window;
    peer->has_session = acceptance->has_session;
  } else if (acceptance->session_generation == peer->session_generation &&
             acceptance->has_session) {
    /* Verification can nest (the routed envelope contains an independently
       signed origin frame). Merge both candidates so the later outer commit
       cannot erase the inner sequence from the replay window. */
    if (acceptance->highest_sequence > peer->highest_sequence) {
      const uint64_t shift = acceptance->highest_sequence - peer->highest_sequence;
      const uint64_t prior = shift >= IDENTITY_WINDOW_BITS
          ? UINT64_C(0) : peer->replay_window << shift;
      peer->highest_sequence = acceptance->highest_sequence;
      peer->replay_window = acceptance->replay_window | prior;
    } else {
      const uint64_t shift = peer->highest_sequence - acceptance->highest_sequence;
      const uint64_t prior = shift >= IDENTITY_WINDOW_BITS
          ? UINT64_C(0) : acceptance->replay_window << shift;
      peer->replay_window |= prior;
    }
  }
  accepted_at = acceptance->accepted_at_ns;
  if (manager->has_now && manager->last_now_ns > accepted_at)
    accepted_at = manager->last_now_ns;
  manager->last_now_ns = accepted_at;
  manager->has_now = 1U;
  manager->owner->last_now = accepted_at;
  manager->owner->has_now = 1U;
  if (acceptance->is_hello &&
      acceptance->session_generation == peer->session_generation &&
      (!peer->active_neighbor ||
       acceptance->expires_at_ns > peer->expires_at_ns)) {
    peer->active_neighbor = 1U;
    peer->transport_address = acceptance->transport_address;
    peer->expires_at_ns = acceptance->expires_at_ns;
  }
}

int uim_identity_address_is_neighbor(const uim_core_identity_manager_t *manager,
                                     uint64_t address, uint64_t now_ns) {
  const identity_peer_t *peer;
  if (manager == NULL || address == 0U) return 0;
  for (peer = manager->peers; peer != NULL; peer = peer->next)
    if (peer->active_neighbor && peer->transport_address == address &&
        peer->expires_at_ns > now_ns)
      return 1;
  return 0;
}

int uim_identity_resolve_peer(const uim_core_identity_manager_t *manager,
    const uint8_t device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES], uint64_t now_ns,
    uint64_t *out_address, uint64_t *out_session_generation) {
  const identity_peer_t *peer;
  if (manager == NULL || device_id == NULL || out_address == NULL ||
      out_session_generation == NULL)
    return 0;
  for (peer = manager->peers; peer != NULL; peer = peer->next) {
    if (peer->active_neighbor && peer->expires_at_ns > now_ns &&
        peer->session_generation != 0U &&
        memcmp(peer->device_id, device_id, sizeof(peer->device_id)) == 0) {
      *out_address = peer->transport_address;
      *out_session_generation = peer->session_generation;
      return 1;
    }
  }
  return 0;
}

int uim_identity_local_device_id(const uim_core_identity_manager_t *manager,
    uint8_t out_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES]) {
  if (manager == NULL || out_device_id == NULL) return 0;
  memcpy(out_device_id, manager->local_device_id, sizeof(manager->local_device_id));
  return 1;
}

static uim_status_t validate_time(const uim_core_identity_manager_t *manager,
                                  const uim_time_point_v1_t *now) {
  if (manager == NULL || now == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (now->struct_size != sizeof(*now) ||
      now->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(now->reserved, 2U) || now->uncertainty_ns != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  if (now->time_domain_id != manager->owner->domain ||
      now->epoch_id != manager->owner->epoch)
    return UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH;
  return UIM_OK;
}

uim_status_t uim_identity_poll(uim_core_runtime_t *runtime,
                               uim_core_identity_manager_t *manager,
                               const uim_time_point_v1_t *now) {
  uim_core_state_t state;
  identity_peer_t *peer;
  uim_status_t status;
  int inactive_neighbor = 0;
  if (runtime == NULL || manager == NULL || manager->owner != runtime)
    return UIM_ERR_INVALID_ARGUMENT;
  status = validate_time(manager, now);
  if (status != UIM_OK) return status;
  if (uim_core_get_state(runtime->core, &state) != UIM_OK ||
      state != UIM_STATE_RUNNING || runtime->quiescing || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (manager->has_now && now->nanoseconds < manager->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  manager->last_now_ns = now->nanoseconds;
  manager->has_now = 1U;
  runtime->last_now = now->nanoseconds;
  runtime->has_now = 1U;
  for (peer = manager->peers; peer != NULL; peer = peer->next) {
    if (peer->active_neighbor && peer->expires_at_ns <= now->nanoseconds) {
      peer->active_neighbor = 0U;
      peer->transport_address = 0U;
      peer->expires_at_ns = 0U;
      inactive_neighbor = 1;
    }
  }
  if (inactive_neighbor && manager->next_hello_ns > now->nanoseconds)
    manager->next_hello_ns = now->nanoseconds;
  if (now->nanoseconds < manager->next_hello_ns) return UIM_OK;
  if (manager->hello_interval_ns > UINT64_MAX - now->nanoseconds)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = uim_core_runtime_message_send_identity_hello(runtime);
  if (status != UIM_OK) return status;
  manager->next_hello_ns = now->nanoseconds + manager->hello_interval_ns;
  return UIM_OK;
}

static uim_status_t validate_query_time(
    const uim_core_identity_manager_t *manager,
    const uim_time_point_v1_t *now) {
  uim_status_t status = validate_time(manager, now);
  if (status != UIM_OK) return status;
  if (manager->has_now && now->nanoseconds < manager->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  return UIM_OK;
}

uim_status_t uim_identity_neighbor_count(
    const uim_core_identity_manager_t *manager,
    const uim_time_point_v1_t *now, uint64_t *out_count) {
  const identity_peer_t *peer;
  uint64_t count = 0U;
  uim_status_t status;
  if (manager == NULL || out_count == NULL) return UIM_ERR_INVALID_ARGUMENT;
  status = validate_query_time(manager, now);
  if (status != UIM_OK) return status;
  for (peer = manager->peers; peer != NULL; peer = peer->next)
    if (peer->active_neighbor && peer->expires_at_ns > now->nanoseconds)
      ++count;
  *out_count = count;
  return UIM_OK;
}

uim_status_t uim_identity_neighbor_at(
    const uim_core_identity_manager_t *manager,
    const uim_time_point_v1_t *now, uint64_t index,
    uim_core_identity_neighbor_v1_t *out) {
  const identity_peer_t *peer;
  uint64_t current = 0U;
  uim_status_t status;
  uim_core_identity_neighbor_v1_t value;
  if (manager == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_IDENTITY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros64(out->reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
  status = validate_query_time(manager, now);
  if (status != UIM_OK) return status;
  for (peer = manager->peers; peer != NULL; peer = peer->next) {
    if (!peer->active_neighbor || peer->expires_at_ns <= now->nanoseconds)
      continue;
    if (current++ != index) continue;
    memset(&value, 0, sizeof(value));
    value.struct_size = sizeof(value);
    value.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
    memcpy(value.device_id, peer->device_id, 16U);
    value.transport_address = peer->transport_address;
    value.session_generation = peer->session_generation;
    value.last_message_sequence = peer->highest_sequence;
    value.expires_at_ns = peer->expires_at_ns;
    *out = value;
    return UIM_OK;
  }
  return UIM_CORE_RUNTIME_ERR_EMPTY;
}

uim_status_t uim_core_runtime_identity_configure(
    uim_core_runtime_t *runtime, const uim_core_identity_config_v1_t *config,
    const uim_identity_trusted_device_v1_t *trusted,
    uint64_t trusted_count_u64) {
  size_t trusted_count;
  if (trusted_count_u64 > UIM_CORE_IDENTITY_MAX_TRUSTED_DEVICES_V1 ||
      trusted_count_u64 > SIZE_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  trusted_count = (size_t)trusted_count_u64;
  if (runtime == NULL) return UIM_ERR_INVALID_ARGUMENT;
  return uim_identity_open(runtime, config, trusted, trusted_count,
                           &runtime->identity);
}

uim_status_t uim_core_runtime_identity_poll(
    uim_core_runtime_t *runtime, const uim_time_point_v1_t *now) {
  uim_status_t status;
  if (runtime == NULL || runtime->identity == NULL || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  status = uim_identity_poll(runtime, runtime->identity, now);
  if (status != UIM_OK) return status;
  if (runtime->routing != NULL) {
    size_t work_used = 0U;
    int immediate = 0, deadline_valid = 0;
    uint64_t deadline = 0U;
    return uim_routing_poll(runtime, runtime->routing, now->nanoseconds, 1U,
        &work_used, &immediate, &deadline_valid, &deadline);
  }
  return UIM_OK;
}

uim_status_t uim_core_runtime_identity_wake(
    uim_core_runtime_t *runtime, const uim_time_point_v1_t *now) {
  uim_core_state_t state;
  if (runtime == NULL || runtime->identity == NULL || now == NULL ||
      runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  if (now->struct_size != sizeof(*now) ||
      now->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1 ||
      now->time_domain_id != runtime->domain || now->epoch_id != runtime->epoch ||
      now->uncertainty_ns != 0U || !zeros64(now->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  if (runtime->identity->has_now &&
      now->nanoseconds < runtime->identity->last_now_ns)
    return UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
  if (runtime->core == NULL || runtime->quiescing ||
      uim_core_get_state(runtime->core, &state) != UIM_OK ||
      state != UIM_STATE_RUNNING)
    return UIM_ERR_INVALID_STATE;
  runtime->identity->next_hello_ns = now->nanoseconds;
  return uim_core_runtime_identity_poll(runtime, now);
}

uim_status_t uim_core_runtime_identity_neighbor_count(
    const uim_core_runtime_t *runtime, const uim_time_point_v1_t *now,
    uint64_t *out_count) {
  if (runtime == NULL || runtime->identity == NULL || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_identity_neighbor_count(runtime->identity, now, out_count);
}

uim_status_t uim_core_runtime_identity_neighbor_at(
    const uim_core_runtime_t *runtime, const uim_time_point_v1_t *now,
    uint64_t index, uim_core_identity_neighbor_v1_t *out_neighbor) {
  if (runtime == NULL || runtime->identity == NULL || runtime->faulted)
    return UIM_ERR_INVALID_STATE;
  return uim_identity_neighbor_at(runtime->identity, now, index, out_neighbor);
}
