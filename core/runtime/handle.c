#include "handle_internal.h"
#include "memory_internal.h"

#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

#define NO_SLOT SIZE_MAX

typedef struct handle_slot {
  uint64_t generation;
  void *object;
  size_t next;
  unsigned char allocated;
  unsigned char retired;
} handle_slot_t;

struct uim_handle_registry {
  uim_pool_t *pool;
  uint64_t domain;
  size_t capacity;
  size_t free_head;
  size_t live;
  size_t retired;
  handle_slot_t slots[];
};

/* Process-wide identity allocator only, never device state. Relaxed CAS is
   sufficient for uniqueness; registry publication is the caller's obligation. */
static _Atomic uint64_t last_domain = UINT64_C(0);

static int allocate_domain(uint64_t *out) {
  uint64_t old = atomic_load_explicit(&last_domain, memory_order_relaxed);
  for (;;) {
    if (old == UINT64_MAX) {
      return 0;
    }
    if (atomic_compare_exchange_weak_explicit(&last_domain, &old, old + 1U,
                                             memory_order_relaxed,
                                             memory_order_relaxed)) {
      *out = old + 1U;
      return 1;
    }
  }
}

static uim_handle_status_t pool_status(uim_status_t status) {
  switch (status) {
    case UIM_OK: return UIM_HANDLE_OK;
    case UIM_ERR_BUDGET_EXCEEDED: return UIM_HANDLE_BUDGET_EXCEEDED;
    case UIM_ERR_OUT_OF_MEMORY: return UIM_HANDLE_NO_MEMORY;
    case UIM_ERR_INVALID_ARGUMENT:
    case UIM_ERR_INVALID_STATE: return UIM_HANDLE_INVALID;
    default: return UIM_HANDLE_INTERNAL;
  }
}

uim_handle_status_t uim_handle_registry_open(uim_core_t *owner, size_t capacity,
                                            uim_handle_registry_t **out_registry) {
  uim_pool_config_t config;
  uim_pool_t *pool = NULL;
  void *storage = NULL;
  uim_handle_registry_t *registry;
  uim_status_t status;
  uint64_t domain;
  size_t bytes;
  size_t i;
  if (out_registry == NULL) {
    return UIM_HANDLE_INVALID;
  }
  *out_registry = NULL;
  if (owner == NULL || capacity == 0U) {
    return UIM_HANDLE_INVALID;
  }
  if ((uintmax_t)capacity > UINT32_MAX ||
      capacity > (SIZE_MAX - sizeof(*registry)) / sizeof(handle_slot_t)) {
    return UIM_HANDLE_OVERFLOW;
  }
  bytes = sizeof(*registry) + capacity * sizeof(handle_slot_t);
  config.capacity = 1U;
  config.object_size = bytes;
  config.alignment = _Alignof(max_align_t);
  status = uim_pool_open(owner, &config, &pool);
  if (status != UIM_OK) {
    return pool_status(status);
  }
  status = uim_pool_take(pool, &storage);
  if (status != UIM_OK) {
    (void)uim_pool_close(&pool);
    return pool_status(status);
  }
  if (!allocate_domain(&domain)) {
    (void)uim_pool_release(pool, &storage);
    (void)uim_pool_close(&pool);
    return UIM_HANDLE_EXHAUSTED;
  }
  registry = (uim_handle_registry_t *)storage;
  registry->pool = pool;
  registry->domain = domain;
  registry->capacity = capacity;
  registry->free_head = 0U;
  registry->live = 0U;
  registry->retired = 0U;
  for (i = 0U; i < capacity; ++i) {
    registry->slots[i].generation = 1U;
    registry->slots[i].next = i + 1U == capacity ? NO_SLOT : i + 1U;
  }
  *out_registry = registry;
  return UIM_HANDLE_OK;
}

int uim_handle_registry_belongs_to(const uim_handle_registry_t *registry,
                                   const uim_core_t *owner) {
  return registry != NULL && owner != NULL &&
         uim_pool_belongs_to(registry->pool, owner);
}

uim_handle_status_t uim_handle_registry_new_id_domain(uint64_t *out_domain) {
  uint64_t domain = 0U;
  if (out_domain == NULL) return UIM_HANDLE_INVALID;
  if (!allocate_domain(&domain)) return UIM_HANDLE_EXHAUSTED;
  *out_domain = domain;
  return UIM_HANDLE_OK;
}

uim_handle_status_t uim_handle_bind(uim_handle_registry_t *registry, void *object,
                                   uim_handle_t *out_handle) {
  handle_slot_t *slot;
  size_t index;
  uim_handle_t handle;
  if (registry == NULL || object == NULL || out_handle == NULL) {
    return UIM_HANDLE_INVALID;
  }
  if (registry->free_head == NO_SLOT) {
    return registry->retired == registry->capacity ? UIM_HANDLE_EXHAUSTED :
                                                   UIM_HANDLE_FULL;
  }
  index = registry->free_head;
  slot = &registry->slots[index];
  registry->free_head = slot->next;
  slot->object = object;
  slot->allocated = 1U;
  ++registry->live;
  handle.instance_domain = registry->domain;
  handle.slot = (uint32_t)index;
  handle.generation = slot->generation;
  *out_handle = handle;
  return UIM_HANDLE_OK;
}

static const handle_slot_t *lookup(const uim_handle_registry_t *registry,
                                    uim_handle_t handle) {
  const handle_slot_t *slot;
  if (registry == NULL || handle.instance_domain == 0U ||
      handle.instance_domain != registry->domain ||
      (size_t)handle.slot >= registry->capacity || handle.generation == 0U) {
    return NULL;
  }
  slot = &registry->slots[handle.slot];
  if (slot->allocated == 0U || slot->retired != 0U ||
      slot->generation != handle.generation) {
    return NULL;
  }
  return slot;
}

uim_handle_status_t uim_handle_resolve(const uim_handle_registry_t *registry,
                                      uim_handle_t handle, void **out_object) {
  const handle_slot_t *slot;
  if (out_object == NULL) {
    return UIM_HANDLE_INVALID;
  }
  *out_object = NULL;
  slot = lookup(registry, handle);
  if (slot == NULL) {
    return UIM_HANDLE_INVALID_HANDLE;
  }
  *out_object = slot->object;
  return UIM_HANDLE_OK;
}

uim_handle_status_t uim_handle_release(uim_handle_registry_t *registry,
                                      uim_handle_t handle, void **out_object) {
  handle_slot_t *slot;
  void *object;
  if (out_object == NULL) {
    return UIM_HANDLE_INVALID;
  }
  *out_object = NULL;
  if (lookup(registry, handle) == NULL) {
    return UIM_HANDLE_INVALID_HANDLE;
  }
  slot = &registry->slots[handle.slot];
  object = slot->object;
  slot->object = NULL;
  slot->allocated = 0U;
  --registry->live;
  if (slot->generation == UINT64_MAX) {
    slot->retired = 1U;
    ++registry->retired;
  } else {
    ++slot->generation;
    slot->next = registry->free_head;
    registry->free_head = handle.slot;
  }
  *out_object = object;
  return UIM_HANDLE_OK;
}

uim_handle_status_t uim_handle_registry_close(uim_handle_registry_t **inout) {
  uim_handle_registry_t *registry;
  uim_pool_t *pool;
  void *storage;
  uim_status_t status;
  if (inout == NULL) {
    return UIM_HANDLE_INVALID;
  }
  registry = *inout;
  if (registry == NULL) {
    return UIM_HANDLE_OK;
  }
  if (registry->live != 0U) {
    return UIM_HANDLE_BUSY;
  }
  pool = registry->pool;
  storage = registry;
  status = uim_pool_release(pool, &storage);
  if (status != UIM_OK) {
    return pool_status(status);
  }
  /* release zeroes registry storage, so only local pool/inout may be used. */
  *inout = NULL;
  return pool_status(uim_pool_close(&pool));
}

#ifdef UIM_HANDLE_TESTING
uim_handle_status_t uim_handle_test_generation(uim_handle_registry_t *registry,
                                               uim_handle_t *handle,
                                               uint64_t generation) {
  if (handle == NULL || generation == 0U ||
      lookup(registry, *handle) == NULL || generation < handle->generation) {
    return UIM_HANDLE_INVALID;
  }
  registry->slots[handle->slot].generation = generation;
  handle->generation = generation;
  return UIM_HANDLE_OK;
}

int uim_handle_test_advance_domain(uint64_t value) {
  uint64_t old = atomic_load_explicit(&last_domain, memory_order_relaxed);
  for (;;) {
    if (value < old) {
      return 0;
    }
    if (atomic_compare_exchange_weak_explicit(&last_domain, &old, value,
                                             memory_order_relaxed,
                                             memory_order_relaxed)) {
      return 1;
    }
  }
}
#endif
