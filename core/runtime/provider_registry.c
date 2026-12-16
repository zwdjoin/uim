#include "provider_registry_internal.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

typedef struct provider_entry {
  uint64_t id;
  uint32_t count;
  uint32_t kinds[UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS];
  size_t capability_refs[UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS];
  unsigned char active;
} provider_entry_t;

struct uim_provider_registry {
  uim_pool_t *pool;
  uim_pool_t *entry_pool;
  uim_core_t *owner;
  size_t capacity;
  provider_entry_t **entries;
};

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
static int valid_desc(const uim_provider_descriptor_v1_t *d) {
  size_t i, j;
  if (d == NULL) return 0;
  if (d->struct_size != sizeof(*d) ||
      d->abi_version != UIM_PROVIDER_REGISTRY_ABI_VERSION_1 ||
      d->logical_provider_id == 0U || d->operation_kind_count == 0U ||
      d->operation_kind_count > UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS ||
      d->flags != 0U || !zeros(d->reserved, 2U)) return 0;
  for (i = 0U; i < d->operation_kind_count; ++i) {
    if (d->operation_kinds[i] == 0U) return 0;
    for (j = 0U; j < i; ++j)
      if (d->operation_kinds[i] == d->operation_kinds[j]) return 0;
  }
  for (; i < UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS; ++i)
    if (d->operation_kinds[i] != 0U) return 0;
  return 1;
}
static provider_entry_t *find(const uim_provider_registry_t *r, uint64_t id) {
  size_t i;
  if (r == NULL) return NULL;
  for (i = 0U; i < r->capacity; ++i)
    if (r->entries[i] != NULL && r->entries[i]->active && r->entries[i]->id == id)
      return r->entries[i];
  return NULL;
}
static int supports_entry(const provider_entry_t *e, uint32_t kind) {
  size_t i;
  if (e == NULL) return 0;
  for (i = 0U; i < e->count; ++i) if (e->kinds[i] == kind) return 1;
  return 0;
}
static int any_refs(const provider_entry_t *e) {
  size_t i;
  for (i = 0U; i < UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS; ++i)
    if (e->capability_refs[i] != 0U) return 1;
  return 0;
}
static int no_operations(uim_provider_operation_refs_t refs) {
  return refs.active == 0U && refs.request_pending == 0U &&
         refs.cancel_pending == 0U && refs.completion_pending == 0U &&
         refs.outcome_unknown == 0U;
}
static void copy_desc(provider_entry_t *e,
                      const uim_provider_descriptor_v1_t *d) {
  e->id = d->logical_provider_id;
  e->count = d->operation_kind_count;
  memcpy(e->kinds, d->operation_kinds, sizeof(e->kinds));
  e->active = 1U;
}

uim_status_t uim_provider_registry_open(uim_core_t *owner, size_t capacity,
                                        uim_provider_registry_t **out) {
  uim_pool_config_t pc, ec;
  uim_pool_t *pool = NULL, *entries_pool = NULL;
  uim_provider_registry_t *r = NULL;
  void *storage = NULL;
  size_t ptr_bytes, object_bytes;
  uim_status_t s;
  if (owner == NULL || out == NULL || *out != NULL || capacity == 0U ||
      !mul_size(capacity, sizeof(provider_entry_t *), &ptr_bytes) ||
      !add_size(sizeof(*r), ptr_bytes, &object_bytes))
    return UIM_ERR_INVALID_ARGUMENT;
  pc.capacity = 1U; pc.object_size = object_bytes;
  pc.alignment = _Alignof(max_align_t);
  s = uim_pool_open(owner, &pc, &pool);
  if (s != UIM_OK) return s;
  s = uim_pool_take(pool, &storage);
  if (s != UIM_OK) { (void)uim_pool_close(&pool); return s; }
  memset(storage, 0, object_bytes);
  r = storage; r->pool = pool; r->owner = owner; r->capacity = capacity;
  r->entries = (provider_entry_t **)(void *)((unsigned char *)storage + sizeof(*r));
  ec.capacity = capacity; ec.object_size = sizeof(provider_entry_t);
  ec.alignment = _Alignof(max_align_t);
  s = uim_pool_open(owner, &ec, &entries_pool);
  if (s != UIM_OK) {
    void *obj = r; (void)uim_pool_release(pool, &obj); (void)uim_pool_close(&pool);
    return s;
  }
  r->entry_pool = entries_pool;
  *out = r;
  return UIM_OK;
}
int uim_provider_registry_belongs_to(const uim_provider_registry_t *r,
                                     const uim_core_t *owner) {
  return r != NULL && r->owner == owner &&
         uim_pool_belongs_to(r->pool, owner) &&
         uim_pool_belongs_to(r->entry_pool, owner);
}
uim_status_t uim_provider_registry_register(uim_provider_registry_t *r,
    const uim_provider_descriptor_v1_t *d) {
  size_t i;
  void *obj = NULL;
  uim_status_t s;
  if (r == NULL || !valid_desc(d)) return UIM_ERR_INVALID_ARGUMENT;
  if (find(r, d->logical_provider_id) != NULL) return UIM_PROVIDER_REGISTRY_ERR_DUPLICATE;
  for (i = 0U; i < r->capacity; ++i) if (r->entries[i] == NULL) break;
  if (i == r->capacity) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  s = uim_pool_take(r->entry_pool, &obj);
  if (s != UIM_OK) return s == UIM_ERR_BUDGET_EXCEEDED ? s :
      s == UIM_ERR_OUT_OF_MEMORY ? s : UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  memset(obj, 0, sizeof(provider_entry_t));
  copy_desc((provider_entry_t *)obj, d);
  r->entries[i] = obj;
  return UIM_OK;
}
uim_status_t uim_provider_registry_query(const uim_provider_registry_t *r,
    uint64_t id, uim_provider_view_v1_t *out) {
  provider_entry_t *e;
  uim_provider_view_v1_t value;
  if (r == NULL || out == NULL || id == 0U) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_PROVIDER_REGISTRY_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (!zeros(out->reserved, 2U)) return UIM_ERR_INVALID_ARGUMENT;
  e = find(r, id);
  if (e == NULL) return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  memset(&value, 0, sizeof(value)); value.struct_size = sizeof(value);
  value.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  value.logical_provider_id = e->id; value.operation_kind_count = e->count;
  memcpy(value.operation_kinds, e->kinds, sizeof(value.operation_kinds));
  *out = value;
  return UIM_OK;
}
uim_status_t uim_provider_registry_replace(uim_provider_registry_t *r,
    uint64_t id, const uim_provider_descriptor_v1_t *d) {
  provider_entry_t *e;
  size_t i, j;
  size_t new_refs[UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS] = {0U};
  if (r == NULL || id == 0U || !valid_desc(d) || d->logical_provider_id != id)
    return UIM_ERR_INVALID_ARGUMENT;
  e = find(r, id); if (e == NULL) return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  for (i = 0U; i < e->count; ++i) {
    if (e->capability_refs[i] == 0U) continue;
    for (j = 0U; j < d->operation_kind_count &&
                d->operation_kinds[j] != e->kinds[i]; ++j) {}
    if (j == d->operation_kind_count) return UIM_ERR_BUSY;
    new_refs[j] = e->capability_refs[i];
  }
  copy_desc(e, d);
  memcpy(e->capability_refs, new_refs, sizeof(new_refs));
  return UIM_OK;
}
uim_status_t uim_provider_registry_unregister(uim_provider_registry_t *r,
                                               uint64_t id) {
  provider_entry_t *e;
  size_t i;
  if (r == NULL || id == 0U) return UIM_ERR_INVALID_ARGUMENT;
  e = find(r, id); if (e == NULL) return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  if (any_refs(e)) return UIM_ERR_BUSY;
  for (i = 0U; i < r->capacity; ++i) if (r->entries[i] == e) break;
  if (i == r->capacity) return UIM_ERR_INTERNAL;
  memset(e, 0, sizeof(*e)); r->entries[i] = NULL;
  return uim_pool_release(r->entry_pool, (void **)&e);
}
int uim_provider_registry_supports(const uim_provider_registry_t *r,
                                   uint64_t id, uint32_t kind) {
  return supports_entry(find(r, id), kind);
}
uim_status_t uim_provider_registry_capability_acquire(
    uim_provider_registry_t *r, uint64_t id, const uint32_t *kinds, size_t n) {
  provider_entry_t *e = find(r, id); size_t i, j;
  if (e == NULL) return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  if (kinds == NULL || n == 0U ||
      n > UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS)
    return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < n; ++i) {
    if (!supports_entry(e, kinds[i])) return UIM_ERR_INVALID_ARGUMENT;
    for (j = 0U; j < i; ++j)
      if (kinds[j] == kinds[i]) return UIM_ERR_INVALID_ARGUMENT;
    for (j = 0U; j < e->count; ++j) if (e->kinds[j] == kinds[i]) break;
    if (e->capability_refs[j] == SIZE_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  }
  for (i = 0U; i < n; ++i)
    for (j = 0U; j < e->count; ++j)
      if (e->kinds[j] == kinds[i]) { ++e->capability_refs[j]; break; }
  return UIM_OK;
}
uim_status_t uim_provider_registry_capability_release(
    uim_provider_registry_t *r, uint64_t id, const uint32_t *kinds, size_t n) {
  provider_entry_t *e = find(r, id); size_t i, j;
  if (e == NULL) return UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND;
  if (kinds == NULL || n == 0U ||
      n > UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS)
    return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < n; ++i) {
    for (j = 0U; j < i; ++j)
      if (kinds[j] == kinds[i]) return UIM_ERR_INVALID_ARGUMENT;
    for (j = 0U; j < e->count && e->kinds[j] != kinds[i]; ++j) {}
    if (j == e->count || e->capability_refs[j] == 0U) return UIM_ERR_INVALID_STATE;
  }
  for (i = 0U; i < n; ++i)
    for (j = 0U; j < e->count; ++j)
      if (e->kinds[j] == kinds[i]) { --e->capability_refs[j]; break; }
  return UIM_OK;
}
uim_status_t uim_provider_registry_preflight_close(const uim_provider_registry_t *r) {
  size_t i;
  if (r == NULL) return UIM_ERR_INVALID_ARGUMENT;
  for (i = 0U; i < r->capacity; ++i)
    if (r->entries[i] != NULL) return UIM_ERR_BUSY;
  return UIM_OK;
}
uim_status_t uim_provider_registry_close(uim_provider_registry_t **inout) {
  uim_provider_registry_t *r; uim_pool_t *ep, *pool; void *obj;
  uim_status_t s;
  if (inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  r = *inout; if (r == NULL) return UIM_OK;
  s = uim_provider_registry_preflight_close(r); if (s != UIM_OK) return s;
  ep = r->entry_pool; pool = r->pool; obj = r;
  s = uim_pool_close(&ep); if (s != UIM_OK) return s;
  s = uim_pool_release(pool, &obj); if (s != UIM_OK) return s;
  *inout = NULL; return uim_pool_close(&pool);
}
