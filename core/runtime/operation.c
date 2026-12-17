#include "operation_internal.h"
#include "memory_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct operation_slot {
  uim_operation_handle_t handle;
  uint64_t completion_sequence;
  uint64_t provider_id;
  uint64_t provider_sequence;
  uint32_t kind;
  uint32_t result_code;
  uint32_t unknown_reason;
  size_t request_size;
  size_t result_size;
  uim_operation_state_t state;
  unsigned char active;
  unsigned char completion_slot_reserved;
  unsigned char completion_pending;
  unsigned char request_delivered;
  unsigned char cancel_pending;
} operation_slot_t;

typedef struct completion_record {
  uim_operation_handle_t handle;
  uim_operation_state_t state;
  uint64_t sequence;
} completion_record_t;

struct uim_operation_manager {
  uim_pool_t *pool;
  uim_handle_registry_t *handles;
  size_t operation_capacity;
  size_t completion_capacity;
  size_t max_request;
  size_t max_result;
  size_t operations_offset;
  size_t operation_stride;
  size_t completions_offset;
  size_t active_operations;
  size_t completion_slots_in_use;
  size_t completion_head;
  size_t completion_tail;
  size_t completion_count;
  uint64_t next_sequence;
  size_t reserved_sequence_credits;
  unsigned char sequence_exhausted;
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
static int round_size(size_t n, size_t align, size_t *out) {
  size_t rem = n % align;
  return add_size(n, rem == 0U ? 0U : align - rem, out);
}
static int layout(size_t q, size_t c, size_t req, size_t result,
                  size_t *ops_offset, size_t *op_stride,
                  size_t *completions_offset, size_t *total) {
  size_t body, ops_bytes, completions_bytes, end_ops;
  if (q == 0U || c == 0U ||
      !round_size(sizeof(uim_operation_manager_t), _Alignof(max_align_t),
                  ops_offset) ||
      !add_size(sizeof(operation_slot_t), req, &body) ||
      !add_size(body, result, &body) ||
      !round_size(body, _Alignof(max_align_t), op_stride) ||
      !mul_size(q, *op_stride, &ops_bytes) ||
      !add_size(*ops_offset, ops_bytes, &end_ops) ||
      !round_size(end_ops, _Alignof(max_align_t), completions_offset) ||
      !mul_size(c, sizeof(completion_record_t), &completions_bytes)) return 0;
  return add_size(*completions_offset, completions_bytes, total);
}
static uim_operation_status_t pool_status(uim_status_t s) {
  switch (s) {
    case UIM_OK: return UIM_OPERATION_OK;
    case UIM_ERR_BUDGET_EXCEEDED: return UIM_OPERATION_BUDGET_EXCEEDED;
    case UIM_ERR_OUT_OF_MEMORY: return UIM_OPERATION_NO_MEMORY;
    case UIM_ERR_INVALID_ARGUMENT: return UIM_OPERATION_OVERFLOW;
    case UIM_ERR_BUSY: return UIM_OPERATION_BUSY;
    default: return UIM_OPERATION_INTERNAL;
  }
}
static operation_slot_t *slot_at(uim_operation_manager_t *m, size_t i) {
  return (operation_slot_t *)(void *)((unsigned char *)m + m->operations_offset +
                                      i * m->operation_stride);
}
static const operation_slot_t *const_slot_at(const uim_operation_manager_t *m,
                                             size_t i) {
  return (const operation_slot_t *)(const void *)
      ((const unsigned char *)m + m->operations_offset + i * m->operation_stride);
}
static unsigned char *request_at(uim_operation_manager_t *m, size_t i) {
  return (unsigned char *)slot_at(m, i) + sizeof(operation_slot_t);
}
static unsigned char *result_at(uim_operation_manager_t *m, size_t i) {
  return request_at(m, i) + m->max_request;
}
static completion_record_t *completion_at(uim_operation_manager_t *m,
                                          size_t i) {
  return (completion_record_t *)(void *)((unsigned char *)m +
      m->completions_offset + i * sizeof(completion_record_t));
}
static int same_handle(uim_operation_handle_t a, uim_operation_handle_t b) {
  return a.instance_domain == b.instance_domain && a.slot == b.slot &&
         a.generation == b.generation;
}
static operation_slot_t *owned_slot(uim_operation_manager_t *m,
                                    const void *object, size_t *out_index) {
  size_t i;
  for (i = 0U; i < m->operation_capacity; ++i)
    if ((const void *)slot_at(m, i) == object) {
      if (out_index != NULL) *out_index = i;
      return slot_at(m, i);
    }
  return NULL;
}
static const operation_slot_t *owned_slot_const(
    const uim_operation_manager_t *m, const void *object) {
  size_t i;
  for (i = 0U; i < m->operation_capacity; ++i)
    if ((const void *)const_slot_at(m, i) == object) return const_slot_at(m, i);
  return NULL;
}
static uim_operation_status_t resolve_slot(uim_operation_manager_t *m,
    uim_operation_handle_t handle, operation_slot_t **out, size_t *out_index) {
  void *object = NULL;
  operation_slot_t *s;
  if (uim_handle_resolve(m->handles, handle, &object) != UIM_HANDLE_OK)
    return UIM_OPERATION_INVALID_HANDLE;
  s = owned_slot(m, object, out_index);
  if (s == NULL || s->active == 0U || !same_handle(s->handle, handle))
    return UIM_OPERATION_INVALID_HANDLE;
  *out = s;
  return UIM_OPERATION_OK;
}
static int find_free_operation(const uim_operation_manager_t *m, size_t *out) {
  size_t i;
  for (i = 0U; i < m->operation_capacity; ++i)
    if (const_slot_at(m, i)->active == 0U) { *out = i; return 1; }
  return 0;
}
static size_t next_index(size_t i, size_t capacity) {
  return i == capacity - 1U ? 0U : i + 1U;
}
static int sequence_credit_available(const uim_operation_manager_t *m) {
  if (m->sequence_exhausted != 0U) return 0;
  /* There must be one sequence beyond those already reserved. This form
     avoids computing UINT64_MAX - next_sequence + 1, which could overflow. */
  return (uint64_t)m->reserved_sequence_credits <=
         UINT64_MAX - m->next_sequence;
}
static uim_operation_status_t publish_terminal(uim_operation_manager_t *m,
    operation_slot_t *s, uim_operation_state_t final_state,
    uint32_t result_code, const void *result, size_t result_size) {
  size_t tail;
  completion_record_t *c;
  if (s->completion_slot_reserved == 0U || s->completion_pending != 0U ||
      m->reserved_sequence_credits == 0U || m->completion_count >=
          m->completion_capacity) return UIM_OPERATION_INTERNAL;
  s->state = final_state;
  s->result_code = result_code;
  s->result_size = result_size;
  if (result_size != 0U) {
    size_t i;
    for (i = 0U; i < m->operation_capacity; ++i)
      if (slot_at(m, i) == s) {
        memcpy(result_at(m, i), result, result_size);
        break;
      }
  }
  s->cancel_pending = 0U;
  tail = m->completion_tail;
  c = completion_at(m, tail);
  c->handle = s->handle;
  c->state = final_state;
  c->sequence = m->next_sequence;
  s->completion_sequence = m->next_sequence;
  s->completion_pending = 1U;
  m->completion_tail = next_index(tail, m->completion_capacity);
  ++m->completion_count;
  --m->reserved_sequence_credits;
  if (m->next_sequence == UINT64_MAX) m->sequence_exhausted = 1U;
  else ++m->next_sequence;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_manager_open(uim_core_t *owner,
    uim_handle_registry_t *handles, size_t q, size_t c, size_t max_request,
    size_t max_result, uim_operation_manager_t **out) {
  size_t ops_offset, op_stride, completions_offset, total;
  uim_pool_config_t config;
  uim_pool_t *pool = NULL;
  void *storage = NULL;
  uim_status_t status;
  uim_operation_manager_t *m;
  if (out == NULL) return UIM_OPERATION_INVALID;
  *out = NULL;
  if (owner == NULL || handles == NULL)
    return UIM_OPERATION_INVALID;
  if (q == 0U || c == 0U) return UIM_OPERATION_INVALID_CONFIG;
  if (!layout(q, c, max_request, max_result, &ops_offset, &op_stride,
              &completions_offset, &total)) return UIM_OPERATION_OVERFLOW;
  config.capacity = 1U; config.object_size = total;
  config.alignment = _Alignof(max_align_t);
  status = uim_pool_open(owner, &config, &pool);
  if (status != UIM_OK) return pool_status(status);
  status = uim_pool_take(pool, &storage);
  if (status != UIM_OK) {
    (void)uim_pool_close(&pool);
    return pool_status(status);
  }
  memset(storage, 0, total);
  m = (uim_operation_manager_t *)storage;
  m->pool = pool; m->handles = handles;
  m->operation_capacity = q; m->completion_capacity = c;
  m->max_request = max_request; m->max_result = max_result;
  m->operations_offset = ops_offset; m->operation_stride = op_stride;
  m->completions_offset = completions_offset;
  m->next_sequence = UINT64_C(1);
  *out = m;
  return UIM_OPERATION_OK;
}

void uim_operation_manager_resource_stats(const uim_operation_manager_t *m,
    size_t *operation_capacity, size_t *active_operations,
    size_t *completion_capacity, size_t *completion_slots_in_use) {
  if (operation_capacity != NULL) *operation_capacity = m == NULL ? 0U : m->operation_capacity;
  if (active_operations != NULL) *active_operations = m == NULL ? 0U : m->active_operations;
  if (completion_capacity != NULL) *completion_capacity = m == NULL ? 0U : m->completion_capacity;
  if (completion_slots_in_use != NULL) *completion_slots_in_use = m == NULL ? 0U : m->completion_slots_in_use;
}

uim_operation_status_t uim_operation_submit_provider(uim_operation_manager_t *m,
    uint64_t provider, uint32_t kind, uint64_t sequence,
    const void *request, size_t request_size, uim_operation_handle_t *out) {
  uim_operation_status_t status;
  uim_operation_handle_t handle;
  operation_slot_t *slot;
  if (m == NULL || provider == 0U || sequence == 0U || out == NULL)
    return UIM_OPERATION_INVALID;
  status = uim_operation_submit(m, kind, request, request_size, &handle);
  if (status != UIM_OPERATION_OK) return status;
  if (resolve_slot(m, handle, &slot, NULL) != UIM_OPERATION_OK)
    return UIM_OPERATION_INTERNAL;
  slot->provider_id = provider;
  slot->provider_sequence = sequence;
  *out = handle;
  return UIM_OPERATION_OK;
}

int uim_operation_lookup_id(const uim_operation_manager_t *m,
    uim_operation_handle_t handle, uint64_t *provider, uint64_t *sequence,
    uint32_t *kind, size_t *request_size, size_t *result_size,
    uim_operation_state_t *state) {
  void *object = NULL;
  const operation_slot_t *slot;
  if (m == NULL || provider == NULL || sequence == NULL || kind == NULL ||
      request_size == NULL || result_size == NULL || state == NULL ||
      uim_handle_resolve(m->handles, handle, &object) != UIM_HANDLE_OK)
    return 0;
  slot = owned_slot_const(m, object);
  if (slot == NULL || slot->active == 0U || !same_handle(slot->handle, handle))
    return 0;
  *provider = slot->provider_id;
  *sequence = slot->provider_sequence;
  *kind = slot->kind;
  *request_size = slot->request_size;
  *result_size = slot->result_size;
  *state = slot->state;
  return 1;
}

int uim_operation_handle_from_public_id(const uim_operation_manager_t *m,
    uint64_t domain, uint64_t sequence, uim_operation_handle_t *out) {
  size_t i;
  if (m == NULL || out == NULL || domain == 0U || sequence == 0U) return 0;
  for (i = 0U; i < m->operation_capacity; ++i) {
    const operation_slot_t *slot = const_slot_at(m, i);
    if (slot->active != 0U && slot->handle.instance_domain == domain &&
        slot->provider_sequence == sequence && slot->provider_id != 0U) {
      *out = slot->handle;
      return 1;
    }
  }
  return 0;
}

int uim_operation_public_id(const uim_operation_manager_t *m,
    uim_operation_handle_t handle, uint64_t *domain, uint64_t *sequence) {
  uint64_t provider, provider_sequence;
  uint32_t kind;
  size_t request_size, result_size;
  uim_operation_state_t state;
  if (domain == NULL || sequence == NULL ||
      !uim_operation_lookup_id(m, handle, &provider, &provider_sequence,
          &kind, &request_size, &result_size, &state) || provider == 0U)
    return 0;
  *domain = handle.instance_domain;
  *sequence = provider_sequence;
  return 1;
}

int uim_operation_result_code(const uim_operation_manager_t *m,
    uim_operation_handle_t handle, uint32_t *out) {
  void *object = NULL;
  const operation_slot_t *slot;
  if (m == NULL || out == NULL ||
      uim_handle_resolve(m->handles, handle, &object) != UIM_HANDLE_OK)
    return 0;
  slot = owned_slot_const(m, object);
  if (slot == NULL || slot->active == 0U || !same_handle(slot->handle, handle))
    return 0;
  *out = slot->result_code;
  return 1;
}

uim_operation_status_t uim_operation_next_provider_request(
    uim_operation_manager_t *m, uint64_t *cursor,
    uim_operation_handle_t *out_handle, uint64_t *provider,
    uint64_t *sequence, uint32_t *kind, size_t *request_size,
    void *buffer, size_t capacity, size_t *required) {
  operation_slot_t *best = NULL;
  size_t i;
  if (m == NULL || cursor == NULL || out_handle == NULL || provider == NULL ||
      sequence == NULL || kind == NULL || request_size == NULL ||
      required == NULL || (buffer == NULL && capacity != 0U))
    return UIM_OPERATION_INVALID;
  for (i = 0U; i < m->operation_capacity; ++i) {
    operation_slot_t *slot = slot_at(m, i);
    if (slot->active != 0U && slot->provider_id != 0U &&
        slot->state == UIM_OPERATION_ACCEPTED &&
        slot->request_delivered == 0U && slot->provider_sequence >= *cursor &&
        (best == NULL || slot->provider_sequence < best->provider_sequence))
      best = slot;
  }
  if (best == NULL) return UIM_OPERATION_EMPTY;
  *required = best->request_size;
  if (capacity < best->request_size) return UIM_OPERATION_TOO_SMALL;
  if (best->request_size != 0U)
    memcpy(buffer, (const unsigned char *)best + sizeof(operation_slot_t),
           best->request_size);
  *out_handle = best->handle;
  *provider = best->provider_id;
  *sequence = best->provider_sequence;
  *kind = best->kind;
  *request_size = best->request_size;
  best->request_delivered = 1U;
  best->state = UIM_OPERATION_RUNNING;
  *cursor = best->provider_sequence + 1U;
  if (*cursor == 0U) *cursor = UINT64_MAX;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_provider_cancel_next(
    const uim_operation_manager_t *m, uint64_t *cursor,
    uim_operation_handle_t *out_handle, uint64_t *provider,
    uint64_t *sequence, uint32_t *kind) {
  const operation_slot_t *best = NULL;
  const operation_slot_t *wrap = NULL;
  size_t i;
  if (m == NULL || cursor == NULL || out_handle == NULL || provider == NULL ||
      sequence == NULL || kind == NULL) return UIM_OPERATION_INVALID;
  for (i = 0U; i < m->operation_capacity; ++i) {
    const operation_slot_t *slot = const_slot_at(m, i);
    if (slot->active == 0U || slot->cancel_pending == 0U) continue;
    if (wrap == NULL || slot->provider_sequence < wrap->provider_sequence)
      wrap = slot;
    if (slot->provider_sequence > *cursor &&
        (best == NULL || slot->provider_sequence < best->provider_sequence))
      best = slot;
  }
  if (best == NULL) best = wrap;
  if (best == NULL) return UIM_OPERATION_EMPTY;
  *out_handle = best->handle;
  *provider = best->provider_id;
  *sequence = best->provider_sequence;
  *kind = best->kind;
  *cursor = best->provider_sequence;
  return UIM_OPERATION_OK;
}

int uim_operation_manager_belongs_to(const uim_operation_manager_t *m,
                                    const uim_core_t *owner) {
  return m != NULL && owner != NULL &&
         uim_pool_belongs_to(m->pool, owner) &&
         uim_handle_registry_belongs_to(m->handles, owner);
}

uim_operation_status_t uim_operation_submit(uim_operation_manager_t *m,
    uint32_t kind, const void *request, size_t request_size,
    uim_operation_handle_t *out_handle) {
  size_t i;
  operation_slot_t *s;
  uim_operation_handle_t handle;
  uim_handle_status_t hs;
  if (m == NULL || out_handle == NULL ||
      (request_size != 0U && request == NULL)) return UIM_OPERATION_INVALID;
  if (request_size > m->max_request) return UIM_OPERATION_TOO_LARGE;
  if (!find_free_operation(m, &i)) return UIM_OPERATION_FULL;
  if (m->completion_slots_in_use == m->completion_capacity)
    return UIM_OPERATION_COMPLETION_FULL;
  if (!sequence_credit_available(m)) return UIM_OPERATION_EXHAUSTED;
  s = slot_at(m, i);
  memset(s, 0, m->operation_stride);
  s->active = 1U; s->kind = kind; s->state = UIM_OPERATION_ACCEPTED;
  s->request_size = request_size; s->completion_slot_reserved = 1U;
  if (request_size != 0U) memcpy(request_at(m, i), request, request_size);
  hs = uim_handle_bind(m->handles, s, &handle);
  if (hs != UIM_HANDLE_OK) {
    memset(s, 0, m->operation_stride);
    return hs == UIM_HANDLE_FULL ? UIM_OPERATION_FULL :
           hs == UIM_HANDLE_EXHAUSTED ? UIM_OPERATION_EXHAUSTED :
           UIM_OPERATION_INTERNAL;
  }
  s->handle = handle;
  ++m->active_operations;
  ++m->completion_slots_in_use;
  ++m->reserved_sequence_credits;
  *out_handle = handle;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_mark_running(uim_operation_manager_t *m,
    uim_operation_handle_t handle) {
  operation_slot_t *s;
  uim_operation_status_t status;
  if (m == NULL) return UIM_OPERATION_INVALID;
  status = resolve_slot(m, handle, &s, NULL);
  if (status != UIM_OPERATION_OK) return status;
  if (s->state != UIM_OPERATION_ACCEPTED) return UIM_OPERATION_INVALID_STATE;
  s->state = UIM_OPERATION_RUNNING;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_cancel_request(uim_operation_manager_t *m,
    uim_operation_handle_t handle) {
  operation_slot_t *s;
  uim_operation_status_t status;
  if (m == NULL) return UIM_OPERATION_INVALID;
  status = resolve_slot(m, handle, &s, NULL);
  if (status != UIM_OPERATION_OK) return status;
  if (s->state == UIM_OPERATION_ACCEPTED)
    return publish_terminal(m, s, UIM_OPERATION_CANCELLED, 0U, NULL, 0U);
  if (s->state == UIM_OPERATION_RUNNING) {
    s->state = UIM_OPERATION_CANCEL_REQUESTED;
    s->cancel_pending = 1U;
    return UIM_OPERATION_OK;
  }
  if (s->state == UIM_OPERATION_CANCEL_REQUESTED) return UIM_OPERATION_DUPLICATE;
  return UIM_OPERATION_INVALID_STATE;
}

uim_operation_status_t uim_operation_mark_unknown(uim_operation_manager_t *m,
    uim_operation_handle_t handle, uint32_t reason) {
  operation_slot_t *s;
  uim_operation_status_t status;
  if (m == NULL) return UIM_OPERATION_INVALID;
  status = resolve_slot(m, handle, &s, NULL);
  if (status != UIM_OPERATION_OK) return status;
  if (s->state != UIM_OPERATION_RUNNING &&
      s->state != UIM_OPERATION_CANCEL_REQUESTED)
    return UIM_OPERATION_INVALID_STATE;
  s->state = UIM_OPERATION_OUTCOME_UNKNOWN;
  s->unknown_reason = reason;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_complete(uim_operation_manager_t *m,
    uim_operation_handle_t handle, uim_operation_result_kind_t kind,
    uint32_t result_code, const void *result, size_t result_size) {
  operation_slot_t *s;
  uim_operation_status_t status;
  uim_operation_state_t final_state;
  if (m == NULL || (result_size != 0U && result == NULL))
    return UIM_OPERATION_INVALID;
  if (result_size > m->max_result) return UIM_OPERATION_TOO_LARGE;
  switch (kind) {
    case UIM_OPERATION_RESULT_SUCCESS: final_state = UIM_OPERATION_COMPLETED; break;
    case UIM_OPERATION_RESULT_FAILURE: final_state = UIM_OPERATION_FAILED; break;
    case UIM_OPERATION_RESULT_CANCELLED: final_state = UIM_OPERATION_CANCELLED; break;
    default: return UIM_OPERATION_INVALID;
  }
  status = resolve_slot(m, handle, &s, NULL);
  if (status != UIM_OPERATION_OK) return status;
  if (s->state == UIM_OPERATION_COMPLETED || s->state == UIM_OPERATION_FAILED ||
      s->state == UIM_OPERATION_CANCELLED) return UIM_OPERATION_DUPLICATE;
  if (s->state != UIM_OPERATION_ACCEPTED && s->state != UIM_OPERATION_RUNNING &&
      s->state != UIM_OPERATION_CANCEL_REQUESTED &&
      s->state != UIM_OPERATION_OUTCOME_UNKNOWN)
    return UIM_OPERATION_INVALID_STATE;
  return publish_terminal(m, s, final_state, result_code, result, result_size);
}

uim_operation_status_t uim_operation_status(const uim_operation_manager_t *m,
    uim_operation_handle_t handle, uim_operation_state_t *out_state) {
  void *object = NULL;
  const operation_slot_t *s;
  if (m == NULL || out_state == NULL) return UIM_OPERATION_INVALID;
  if (uim_handle_resolve(m->handles, handle, &object) != UIM_HANDLE_OK)
    return UIM_OPERATION_INVALID_HANDLE;
  s = owned_slot_const(m, object);
  if (s == NULL || s->active == 0U || !same_handle(s->handle, handle))
    return UIM_OPERATION_INVALID_HANDLE;
  *out_state = s->state;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_read_result(
    const uim_operation_manager_t *m, uim_operation_handle_t handle,
    void *buffer, size_t capacity, size_t *out_required,
    uint32_t *out_result_code) {
  void *object = NULL;
  const operation_slot_t *s;
  size_t i;
  if (m == NULL || out_required == NULL || out_result_code == NULL ||
      (buffer == NULL && capacity != 0U)) return UIM_OPERATION_INVALID;
  if (uim_handle_resolve(m->handles, handle, &object) != UIM_HANDLE_OK)
    return UIM_OPERATION_INVALID_HANDLE;
  s = owned_slot_const(m, object);
  if (s == NULL || s->active == 0U || !same_handle(s->handle, handle))
    return UIM_OPERATION_INVALID_HANDLE;
  if (s->state != UIM_OPERATION_COMPLETED && s->state != UIM_OPERATION_FAILED &&
      s->state != UIM_OPERATION_CANCELLED) return UIM_OPERATION_INVALID_STATE;
  *out_required = s->result_size;
  *out_result_code = s->result_code;
  if (capacity < s->result_size) return UIM_OPERATION_TOO_SMALL;
  if (s->result_size != 0U) {
    for (i = 0U; i < m->operation_capacity; ++i)
      if (const_slot_at(m, i) == s) {
        memcpy(buffer, (const unsigned char *)m + m->operations_offset +
            i * m->operation_stride + sizeof(operation_slot_t) + m->max_request,
            s->result_size);
        break;
      }
  }
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_next_completion(
    const uim_operation_manager_t *m, uim_operation_handle_t *out_handle,
    uim_operation_state_t *out_state, uint64_t *out_sequence) {
  completion_record_t c;
  const completion_record_t *source;
  if (m == NULL || out_handle == NULL || out_state == NULL || out_sequence == NULL)
    return UIM_OPERATION_INVALID;
  if (m->completion_count == 0U) {
    memset(out_handle, 0, sizeof(*out_handle));
    *out_state = UIM_OPERATION_ACCEPTED;
    *out_sequence = 0U;
    return UIM_OPERATION_EMPTY;
  }
  source = (const completion_record_t *)(const void *)
      ((const unsigned char *)m + m->completions_offset +
       m->completion_head * sizeof(completion_record_t));
  c = *source;
  *out_handle = c.handle; *out_state = c.state; *out_sequence = c.sequence;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_ack_completion(uim_operation_manager_t *m,
    uim_operation_handle_t handle) {
  operation_slot_t *s;
  uim_operation_status_t status;
  completion_record_t *c;
  if (m == NULL) return UIM_OPERATION_INVALID;
  status = resolve_slot(m, handle, &s, NULL);
  if (status != UIM_OPERATION_OK) return status;
  if (s->completion_pending == 0U || m->completion_count == 0U)
    return UIM_OPERATION_INVALID_STATE;
  c = completion_at(m, m->completion_head);
  if (!same_handle(c->handle, handle)) return UIM_OPERATION_INVALID_STATE;
  memset(c, 0, sizeof(*c));
  m->completion_head = next_index(m->completion_head, m->completion_capacity);
  --m->completion_count;
  --m->completion_slots_in_use;
  s->completion_pending = 0U;
  s->completion_slot_reserved = 0U;
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_release(uim_operation_manager_t *m,
    uim_operation_handle_t handle) {
  operation_slot_t *s;
  uim_operation_status_t status;
  uim_handle_status_t hs;
  void *object = NULL;
  if (m == NULL) return UIM_OPERATION_INVALID;
  status = resolve_slot(m, handle, &s, NULL);
  if (status != UIM_OPERATION_OK) return status;
  if ((s->state != UIM_OPERATION_COMPLETED && s->state != UIM_OPERATION_FAILED &&
       s->state != UIM_OPERATION_CANCELLED) ||
      s->completion_slot_reserved != 0U || s->completion_pending != 0U)
    return UIM_OPERATION_BUSY;
  hs = uim_handle_release(m->handles, handle, &object);
  if (hs != UIM_HANDLE_OK) return UIM_OPERATION_INTERNAL;
  if (object != s) return UIM_OPERATION_INTERNAL;
  {
    size_t index;
    (void)owned_slot(m, s, &index);
    memset(s, 0, m->operation_stride);
    --m->active_operations;
  }
  return UIM_OPERATION_OK;
}

uim_operation_status_t uim_operation_manager_close(uim_operation_manager_t **inout) {
  uim_operation_manager_t *m;
  uim_pool_t *pool;
  void *storage;
  uim_status_t status;
  if (inout == NULL) return UIM_OPERATION_INVALID;
  m = *inout;
  if (m == NULL) return UIM_OPERATION_OK;
  if (m->active_operations != 0U || m->completion_count != 0U ||
      m->completion_slots_in_use != 0U || m->reserved_sequence_credits != 0U)
    return UIM_OPERATION_BUSY;
  pool = m->pool; storage = m;
  status = uim_pool_release(pool, &storage);
  if (status != UIM_OK) return pool_status(status);
  *inout = NULL;
  return pool_status(uim_pool_close(&pool));
}

uim_operation_status_t uim_operation_manager_preflight_close(
    const uim_operation_manager_t *m) {
  if (m == NULL) return UIM_OPERATION_INVALID;
  return m->active_operations == 0U && m->completion_count == 0U &&
         m->completion_slots_in_use == 0U && m->reserved_sequence_credits == 0U
      ? UIM_OPERATION_OK : UIM_OPERATION_BUSY;
}

uim_operation_status_t uim_operation_consume_completion(
    uim_operation_manager_t *m, uim_operation_handle_t handle,
    void *buffer, size_t capacity, size_t *required) {
  operation_slot_t *slot;
  completion_record_t *completion;
  uim_operation_status_t status;
  uim_handle_status_t handle_status;
  void *object = NULL;
  size_t index = 0U;
  if (m == NULL || required == NULL || (buffer == NULL && capacity != 0U))
    return UIM_OPERATION_INVALID;
  status = resolve_slot(m, handle, &slot, &index);
  if (status != UIM_OPERATION_OK) return status;
  if (slot->completion_pending == 0U || slot->completion_slot_reserved == 0U ||
      m->completion_count == 0U) return UIM_OPERATION_INVALID_STATE;
  completion = completion_at(m, m->completion_head);
  if (!same_handle(completion->handle, handle))
    return UIM_OPERATION_INVALID_STATE;
  *required = slot->result_size;
  if (capacity < slot->result_size) return UIM_OPERATION_TOO_SMALL;
  handle_status = uim_handle_resolve(m->handles, handle, &object);
  if (handle_status != UIM_HANDLE_OK || object != slot)
    return UIM_OPERATION_INTERNAL;
  handle_status = uim_handle_release(m->handles, handle, &object);
  if (handle_status != UIM_HANDLE_OK || object != slot)
    return UIM_OPERATION_INTERNAL;
  if (slot->result_size != 0U)
    memcpy(buffer, result_at(m, index), slot->result_size);
  memset(completion, 0, sizeof(*completion));
  m->completion_head = next_index(m->completion_head, m->completion_capacity);
  --m->completion_count;
  --m->completion_slots_in_use;
  --m->active_operations;
  memset(slot, 0, m->operation_stride);
  return UIM_OPERATION_OK;
}

void uim_operation_provider_refs(const uim_operation_manager_t *m,
                                uint64_t provider_id,
                                uim_provider_operation_refs_t *out) {
  size_t i;
  if (out == NULL)
    return;
  memset(out, 0, sizeof(*out));
  if (m == NULL || provider_id == 0U)
    return;
  for (i = 0U; i < m->operation_capacity; ++i) {
    const operation_slot_t *s = const_slot_at(m, i);
    if (s->active == 0U || s->provider_id != provider_id)
      continue;
    ++out->active;
    if (s->request_delivered == 0U)
      ++out->request_pending;
    if (s->cancel_pending != 0U)
      ++out->cancel_pending;
    if (s->completion_pending != 0U)
      ++out->completion_pending;
    if (s->state == UIM_OPERATION_OUTCOME_UNKNOWN)
      ++out->outcome_unknown;
  }
}

#ifdef UIM_OPERATION_TESTING
int uim_operation_test_sequence(uim_operation_manager_t *m, uint64_t value) {
  size_t i;
  if (m == NULL || value < m->next_sequence || m->active_operations != 0U ||
      m->sequence_exhausted != 0U) return 0;
  for (i = 0U; i < m->completion_capacity; ++i) {
    const completion_record_t *c = (const completion_record_t *)(const void *)
        ((const unsigned char *)m + m->completions_offset +
         i * sizeof(completion_record_t));
    if (c->sequence != 0U) return 0;
  }
  m->next_sequence = value;
  return 1;
}
#endif
