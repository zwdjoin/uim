#include "capability_registry_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct capability_slot {
  uint64_t sequence;
  uim_capability_descriptor_v1_t descriptor;
  unsigned char active;
} capability_slot_t;

struct uim_capability_registry {
  uim_pool_t *pool;
  uim_pool_t *slots_pool;
  uim_core_t *owner;
  uim_handle_registry_t *handles;
  uim_provider_registry_t *providers;
  size_t capacity, parameter_budget, parameter_used, live;
  uint64_t domain, next_sequence;
  capability_slot_t **slots;
};

uint32_t uim_capability_abi_version(void) {
  return UIM_CAPABILITY_ABI_VERSION_1;
}

static int add_size(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a) return 0;
  *out = a + b;
  return 1;
}
static int mul_size(size_t a, size_t b, size_t *out) {
  if (b != 0U && a > SIZE_MAX / b) return 0;
  *out = a * b;
  return 1;
}
static int zeros(const uint64_t *p, size_t n) {
  size_t i;
  for (i = 0U; i < n; ++i) if (p[i] != 0U) return 0;
  return 1;
}
static int valid_descriptor(const uim_capability_descriptor_v1_t *d) {
  size_t i, j;
  if (d == NULL || d->struct_size != sizeof(*d) ||
      d->abi_version != UIM_CAPABILITY_ABI_VERSION_1 ||
      d->capability_kind == 0U || d->logical_provider_id == 0U ||
      d->operation_kind_count == 0U ||
      d->operation_kind_count > UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS ||
      d->parameter_size > UIM_CAPABILITY_MAX_PARAMETER_BYTES || d->flags != 0U ||
      !zeros(d->reserved, 2U)) return 0;
  for (i = 0U; i < d->operation_kind_count; ++i) {
    if (d->operation_kinds[i] == 0U) return 0;
    for (j = 0U; j < i; ++j)
      if (d->operation_kinds[i] == d->operation_kinds[j]) return 0;
  }
  for (; i < UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS; ++i)
    if (d->operation_kinds[i] != 0U) return 0;
  for (i = d->parameter_size; i < UIM_CAPABILITY_MAX_PARAMETER_BYTES; ++i)
    if (d->parameter_bytes[i] != 0U) return 0;
  return 1;
}
static capability_slot_t *find(const uim_capability_registry_t *r,
                               const uim_capability_id_v1_t *id) {
  size_t i;
  if (r == NULL || id == NULL || id->opaque[0] == 0U || id->opaque[1] == 0U ||
      id->opaque[0] != r->domain) return NULL;
  for (i = 0U; i < r->capacity; ++i)
    if (r->slots[i] != NULL && r->slots[i]->active &&
        r->slots[i]->sequence == id->opaque[1]) return r->slots[i];
  return NULL;
}
static uim_status_t handle_status(uim_handle_status_t s) {
  switch (s) {
  case UIM_HANDLE_OK: return UIM_OK;
  case UIM_HANDLE_FULL: return UIM_ERR_BUSY;
  case UIM_HANDLE_EXHAUSTED:
  case UIM_HANDLE_OVERFLOW: return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_HANDLE_BUDGET_EXCEEDED: return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_HANDLE_NO_MEMORY: return UIM_ERR_OUT_OF_MEMORY;
  default: return UIM_ERR_INTERNAL;
  }
}
uim_status_t uim_capability_registry_open(uim_core_t *owner,
    uim_handle_registry_t *handles, uim_provider_registry_t *providers,
    size_t capacity, size_t parameter_budget, uim_capability_registry_t **out) {
  uim_pool_config_t pc, sc;
  uim_pool_t *pool = NULL, *slots_pool = NULL;
  void *storage = NULL;
  uim_capability_registry_t *r;
  uim_handle_t anchor;
  void *anchor_object = NULL;
  size_t ptr_bytes, bytes;
  uim_status_t s;
  uim_handle_status_t hs;
  if (owner == NULL || handles == NULL || providers == NULL || out == NULL ||
      *out != NULL || capacity == 0U ||
      !uim_handle_registry_belongs_to(handles, owner) ||
      !uim_provider_registry_belongs_to(providers, owner) ||
      !mul_size(capacity, sizeof(capability_slot_t *), &ptr_bytes) ||
      !add_size(sizeof(*r), ptr_bytes, &bytes)) return UIM_ERR_INVALID_ARGUMENT;
  pc.capacity = 1U; pc.object_size = bytes; pc.alignment = _Alignof(max_align_t);
  s = uim_pool_open(owner, &pc, &pool);
  if (s != UIM_OK) return s;
  s = uim_pool_take(pool, &storage);
  if (s != UIM_OK) { (void)uim_pool_close(&pool); return s; }
  memset(storage, 0, bytes);
  r = (uim_capability_registry_t *)storage;
  r->pool = pool; r->owner = owner; r->handles = handles; r->providers = providers;
  r->capacity = capacity; r->parameter_budget = parameter_budget;
  r->slots = (capability_slot_t **)(void *)((unsigned char *)storage + sizeof(*r));
  memset(&anchor, 0, sizeof(anchor));
  hs = uim_handle_bind(handles, r, &anchor);
  if (hs != UIM_HANDLE_OK) { s = handle_status(hs); goto fail; }
  r->domain = anchor.instance_domain;
  hs = uim_handle_release(handles, anchor, &anchor_object);
  if (hs != UIM_HANDLE_OK || anchor_object != r) {
    s = UIM_ERR_INTERNAL; goto fail;
  }
  sc.capacity = capacity; sc.object_size = sizeof(capability_slot_t);
  sc.alignment = _Alignof(max_align_t);
  s = uim_pool_open(owner, &sc, &slots_pool);
  if (s != UIM_OK) goto fail;
  r->slots_pool = slots_pool;
  *out = r;
  return UIM_OK;
fail:
  if (slots_pool != NULL) (void)uim_pool_close(&slots_pool);
  { void *obj = r; (void)uim_pool_release(pool, &obj); (void)uim_pool_close(&pool); }
  return s;
}
int uim_capability_registry_belongs_to(const uim_capability_registry_t *r,
                                       const uim_core_t *owner) {
  return r != NULL && r->owner == owner && uim_pool_belongs_to(r->pool, owner) &&
         uim_pool_belongs_to(r->slots_pool, owner);
}
uim_status_t uim_capability_registry_create(uim_capability_registry_t *r,
    const uim_capability_descriptor_v1_t *d, uim_capability_id_v1_t *out) {
  size_t i;
  capability_slot_t *slot;
  uim_capability_id_v1_t id;
  uim_handle_status_t hs;
  uim_status_t s;
  void *storage = NULL;
  if (r == NULL || d == NULL || out == NULL || !valid_descriptor(d))
    return UIM_ERR_INVALID_ARGUMENT;
  if (r->live == r->capacity) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  if (d->parameter_size > r->parameter_budget - r->parameter_used)
    return UIM_ERR_BUDGET_EXCEEDED;
  if (r->next_sequence == UINT64_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  if (!uim_provider_registry_supports(r->providers, d->logical_provider_id,
                                      d->operation_kinds[0]))
    return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  for (i = 1U; i < d->operation_kind_count; ++i)
    if (!uim_provider_registry_supports(r->providers, d->logical_provider_id,
                                        d->operation_kinds[i]))
      return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  s = uim_provider_registry_capability_acquire(r->providers,
      d->logical_provider_id, d->operation_kinds, d->operation_kind_count);
  if (s != UIM_OK) return s;
  s = uim_pool_take(r->slots_pool, &storage);
  if (s != UIM_OK) {
    (void)uim_provider_registry_capability_release(r->providers,
        d->logical_provider_id, d->operation_kinds, d->operation_kind_count);
    return s;
  }
  slot = (capability_slot_t *)storage;
  memset(slot, 0, sizeof(*slot));
  slot->sequence = r->next_sequence + 1U;
  slot->descriptor = *d;
  slot->active = 1U;
  for (i = 0U; i < r->capacity; ++i) if (r->slots[i] == NULL) break;
  if (i == r->capacity) {
    void *obj = slot; (void)uim_pool_release(r->slots_pool, &obj);
    (void)uim_provider_registry_capability_release(r->providers,
        d->logical_provider_id, d->operation_kinds, d->operation_kind_count);
    return UIM_ERR_INTERNAL;
  }
  id.opaque[0] = r->domain; id.opaque[1] = slot->sequence;
  r->slots[i] = slot; r->next_sequence = slot->sequence;
  r->parameter_used += d->parameter_size; ++r->live;
  *out = id;
  return UIM_OK;
}
uim_status_t uim_capability_registry_query(const uim_capability_registry_t *r,
    const uim_capability_id_v1_t *id, uim_capability_view_v1_t *out) {
  capability_slot_t *slot;
  uim_capability_view_v1_t view;
  if (r == NULL || id == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CAPABILITY_ABI_VERSION_1) return UIM_ERR_ABI_MISMATCH;
  if (out->flags != 0U || !zeros(out->reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
  slot = find(r, id);
  if (slot == NULL) return UIM_CAPABILITY_ERR_NOT_FOUND;
  view = slot->descriptor;
  *out = view;
  return UIM_OK;
}

size_t uim_capability_registry_count(const uim_capability_registry_t *r) {
  return r == NULL ? 0U : r->live;
}

size_t uim_capability_registry_capacity(const uim_capability_registry_t *r) {
  return r == NULL ? 0U : r->capacity;
}

uim_status_t uim_capability_registry_at(const uim_capability_registry_t *r,
    size_t index, uim_capability_id_v1_t *out_id,
    uim_capability_view_v1_t *out_view) {
  size_t i, current = 0U;
  if (r == NULL || out_id == NULL || out_view == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (out_view->struct_size != sizeof(*out_view) ||
      out_view->abi_version != UIM_CAPABILITY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out_view->flags != 0U || !zeros(out_view->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < r->capacity; ++i) {
    const capability_slot_t *slot = r->slots[i];
    if (slot == NULL || slot->active == 0U) continue;
    if (current == index) {
      uim_capability_id_v1_t id;
      uim_capability_view_v1_t view;
      id.opaque[0] = r->domain;
      id.opaque[1] = slot->sequence;
      view = slot->descriptor;
      *out_id = id;
      *out_view = view;
      return UIM_OK;
    }
    ++current;
  }
  return UIM_CAPABILITY_ERR_NOT_FOUND;
}

uim_status_t uim_capability_registry_release(uim_capability_registry_t *r,
    const uim_capability_id_v1_t *id) {
  size_t i;
  uint32_t parameter_size;
  capability_slot_t *slot;
  uim_status_t s;
  void *obj;
  if (r == NULL || id == NULL) return UIM_ERR_INVALID_ARGUMENT;
  slot = find(r, id);
  if (slot == NULL) return UIM_CAPABILITY_ERR_NOT_FOUND;
  for (i = 0U; i < r->capacity; ++i) if (r->slots[i] == slot) break;
  if (i == r->capacity) return UIM_ERR_INTERNAL;
  parameter_size = slot->descriptor.parameter_size;
  s = uim_provider_registry_capability_release(r->providers,
      slot->descriptor.logical_provider_id, slot->descriptor.operation_kinds,
      slot->descriptor.operation_kind_count);
  if (s != UIM_OK) return s;
  obj = slot;
  s = uim_pool_release(r->slots_pool, &obj);
  if (s != UIM_OK) {
    (void)uim_provider_registry_capability_acquire(r->providers,
        slot->descriptor.logical_provider_id, slot->descriptor.operation_kinds,
        slot->descriptor.operation_kind_count);
    return s;
  }
  r->slots[i] = NULL;
  r->parameter_used -= parameter_size;
  --r->live;
  return UIM_OK;
}
uim_status_t uim_capability_registry_preflight_close(
    const uim_capability_registry_t *r) {
  return r != NULL && r->live == 0U ? UIM_OK : UIM_ERR_BUSY;
}
uim_status_t uim_capability_registry_close(uim_capability_registry_t **inout) {
  uim_capability_registry_t *r;
  void *obj;
  uim_status_t s;
  if (inout == NULL || *inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  r = *inout;
  if (r->live != 0U) return UIM_ERR_BUSY;
  s = uim_pool_close(&r->slots_pool);
  if (s != UIM_OK) return s;
  obj = r;
  s = uim_pool_release(r->pool, &obj);
  if (s != UIM_OK) return s;
  s = uim_pool_close(&r->pool);
  if (s == UIM_OK) *inout = NULL;
  return s;
}
