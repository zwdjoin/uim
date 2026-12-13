#include "timer_internal.h"
#include "memory_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define TIMER_ENVELOPE_SIZE UIM_TIMER_EVENT_ENVELOPE_SIZE
#define TIMER_POISON_NONE 0U
#define TIMER_POISON_CONFIG 1U
#define TIMER_POISON_QUEUE 2U

typedef struct timer_slot {
  uim_timer_handle_t handle;
  uint64_t deadline;
  uint64_t period;
  uint64_t ordinal;
  uint64_t sequence;
  uint32_t event_type;
  size_t payload_size;
  unsigned char active;
} timer_slot_t;

struct uim_timer_manager {
  uim_pool_t *pool;
  uim_handle_registry_t *handles;
  uim_event_queue_t *events;
  size_t capacity;
  size_t max_payload;
  size_t slots_offset;
  size_t stride;
  uint64_t next_sequence;
  uint64_t last_now;
  unsigned char has_now;
  unsigned char sequence_exhausted;
  unsigned char poison;
};

static int add_size(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a) return 0;
  *out = a + b;
  return 1;
}
static int round_size(size_t n, size_t align, size_t *out) {
  size_t rem = n % align;
  return add_size(n, rem == 0U ? 0U : align - rem, out);
}
static uim_timer_status_t pool_status(uim_status_t s) {
  switch (s) {
    case UIM_OK: return UIM_TIMER_OK;
    case UIM_ERR_BUDGET_EXCEEDED: return UIM_TIMER_BUDGET_EXCEEDED;
    case UIM_ERR_OUT_OF_MEMORY: return UIM_TIMER_NO_MEMORY;
    case UIM_ERR_INVALID_ARGUMENT: return UIM_TIMER_OVERFLOW;
    case UIM_ERR_BUSY: return UIM_TIMER_BUSY;
    default: return UIM_TIMER_INTERNAL;
  }
}
static int layout(size_t capacity, size_t payload, size_t *offset,
                  size_t *stride, size_t *total) {
  size_t body;
  if (capacity == 0U ||
      !round_size(sizeof(uim_timer_manager_t), _Alignof(max_align_t), offset) ||
      !add_size(sizeof(timer_slot_t), TIMER_ENVELOPE_SIZE, &body) ||
      !add_size(body, payload, &body) ||
      !round_size(body, _Alignof(max_align_t), stride) || *stride == 0U ||
      capacity > SIZE_MAX / *stride) return 0;
  return add_size(*offset, capacity * *stride, total);
}
static unsigned char *slot_at(uim_timer_manager_t *m, size_t i) {
  return (unsigned char *)m + m->slots_offset + i * m->stride;
}
static timer_slot_t *slot_record(uim_timer_manager_t *m, size_t i) {
  return (timer_slot_t *)(void *)slot_at(m, i);
}
static unsigned char *event_payload(uim_timer_manager_t *m, size_t i) {
  return slot_at(m, i) + sizeof(timer_slot_t);
}
static void put_le(unsigned char *dst, uint64_t value, size_t bytes) {
  size_t i;
  for (i = 0U; i < bytes; ++i) dst[i] = (unsigned char)(value >> (8U * i));
}
static void encode_event(unsigned char *dst, const timer_slot_t *s,
                         const unsigned char *payload) {
  put_le(dst, s->handle.instance_domain, 8U);
  put_le(dst + 8U, s->handle.slot, 4U);
  put_le(dst + 12U, s->handle.generation, 8U);
  put_le(dst + 20U, s->ordinal, 8U);
  put_le(dst + 28U, (uint64_t)s->payload_size, 8U);
  if (s->payload_size != 0U)
    memmove(dst + TIMER_ENVELOPE_SIZE, payload, s->payload_size);
}
static uim_timer_status_t poison_status(const uim_timer_manager_t *m) {
  return m->poison == TIMER_POISON_CONFIG ? UIM_TIMER_CONFIG_MISMATCH :
         m->poison == TIMER_POISON_QUEUE ? UIM_TIMER_QUEUE_EXHAUSTED :
         UIM_TIMER_OK;
}
static int find_free(const uim_timer_manager_t *m, size_t *out) {
  size_t i;
  for (i = 0U; i < m->capacity; ++i) {
    const timer_slot_t *s = (const timer_slot_t *)(const void *)
        ((const unsigned char *)m + m->slots_offset + i * m->stride);
    if (s->active == 0U) { *out = i; return 1; }
  }
  return 0;
}
static uim_timer_status_t retire(uim_timer_manager_t *m, timer_slot_t *s) {
  void *object = NULL;
  uim_handle_status_t hs = uim_handle_release(m->handles, s->handle, &object);
  if (hs != UIM_HANDLE_OK) return UIM_TIMER_INTERNAL;
  memset(s, 0, m->stride);
  return object == s ? UIM_TIMER_OK : UIM_TIMER_INTERNAL;
}
static timer_slot_t *owned_slot(uim_timer_manager_t *m, const void *object) {
  size_t i;
  for (i = 0U; i < m->capacity; ++i)
    if ((const void *)slot_record(m, i) == object) return slot_record(m, i);
  return NULL;
}
static int earlier(const timer_slot_t *a, const timer_slot_t *b) {
  return a->deadline < b->deadline ||
         (a->deadline == b->deadline && a->sequence < b->sequence);
}
static void wake_view(uim_timer_manager_t *m, uint64_t now,
                      int *immediate, int *valid, uint64_t *wake) {
  size_t i;
  timer_slot_t *best = NULL;
  *immediate = 0; *valid = 0; *wake = 0U;
  for (i = 0U; i < m->capacity; ++i) {
    timer_slot_t *s = slot_record(m, i);
    if (s->active == 0U) continue;
    if (best == NULL || earlier(s, best)) best = s;
  }
  if (best == NULL) return;
  *valid = 1;
  if (best->deadline <= now) {
    *immediate = 1;
    *wake = now;
  } else {
    *wake = best->deadline;
  }
}

uim_timer_status_t uim_timer_manager_open(uim_core_t *owner,
    uim_handle_registry_t *handles, uim_event_queue_t *events,
    size_t capacity, size_t max_payload, uim_timer_manager_t **out) {
  size_t offset, stride, total;
  uim_pool_config_t config;
  uim_pool_t *pool = NULL;
  void *storage = NULL;
  uim_status_t status;
  uim_timer_manager_t *m;
  if (out == NULL) return UIM_TIMER_INVALID;
  *out = NULL;
  if (owner == NULL || handles == NULL || events == NULL || capacity == 0U)
    return UIM_TIMER_INVALID;
  if (!layout(capacity, max_payload, &offset, &stride, &total))
    return UIM_TIMER_OVERFLOW;
  config.capacity = 1U;
  config.object_size = total;
  config.alignment = _Alignof(max_align_t);
  status = uim_pool_open(owner, &config, &pool);
  if (status != UIM_OK) return pool_status(status);
  status = uim_pool_take(pool, &storage);
  if (status != UIM_OK) {
    (void)uim_pool_close(&pool);
    return pool_status(status);
  }
  memset(storage, 0, total);
  m = (uim_timer_manager_t *)storage;
  m->pool = pool; m->handles = handles; m->events = events;
  m->capacity = capacity; m->max_payload = max_payload;
  m->slots_offset = offset; m->stride = stride;
  m->next_sequence = UINT64_C(1);
  *out = m;
  return UIM_TIMER_OK;
}

int uim_timer_manager_belongs_to(const uim_timer_manager_t *m,
                                 const uim_core_t *owner) {
  return m != NULL && owner != NULL &&
         uim_pool_belongs_to(m->pool, owner) &&
         uim_handle_registry_belongs_to(m->handles, owner) &&
         uim_event_queue_belongs_to(m->events, owner);
}

int uim_timer_manager_has_pending_events(const uim_timer_manager_t *m,
                                         int *out_pending) {
  return m != NULL &&
         uim_event_queue_has_items(m->events, out_pending);
}

uim_timer_status_t uim_timer_manager_preflight_close(const uim_timer_manager_t *m) {
  size_t i;
  if (m == NULL) return UIM_TIMER_INVALID;
  for (i = 0U; i < m->capacity; ++i)
    if (slot_record((uim_timer_manager_t *)m, i)->active != 0U)
      return UIM_TIMER_BUSY;
  return UIM_TIMER_OK;
}

uim_timer_status_t uim_timer_cancel_all(uim_timer_manager_t *m, size_t *out_count) {
  size_t i, count = 0U;
  uim_timer_status_t status;
  if (m == NULL || out_count == NULL) return UIM_TIMER_INVALID;
  for (i = 0U; i < m->capacity; ++i) {
    timer_slot_t *s = slot_record(m, i);
    if (s->active != 0U) {
      status = retire(m, s);
      if (status != UIM_TIMER_OK) return status;
      ++count;
    }
  }
  *out_count = count;
  return UIM_TIMER_OK;
}

uim_timer_status_t uim_timer_schedule(uim_timer_manager_t *m,
    uint64_t now, uint64_t deadline, uint64_t period, uint32_t type,
    const void *payload, size_t payload_size, uim_timer_handle_t *out) {
  uim_timer_status_t poisoned;
  size_t index;
  timer_slot_t *s;
  uim_timer_handle_t handle;
  uim_handle_status_t hs;
  if (m == NULL || out == NULL || (payload_size != 0U && payload == NULL))
    return UIM_TIMER_INVALID;
  poisoned = poison_status(m);
  if (poisoned != UIM_TIMER_OK) return poisoned;
  if (payload_size > m->max_payload) return UIM_TIMER_INVALID;
  if (m->has_now != 0U && now < m->last_now)
    return UIM_TIMER_CLOCK_REGRESSION;
  if (deadline < now) return UIM_TIMER_INVALID;
  if (m->sequence_exhausted != 0U) return UIM_TIMER_EXHAUSTED;
  if (!find_free(m, &index)) return UIM_TIMER_FULL;
  s = slot_record(m, index);
  s->deadline = deadline; s->period = period; s->ordinal = UINT64_C(1);
  s->sequence = m->next_sequence; s->event_type = type;
  s->payload_size = payload_size; s->active = 1U;
  if (payload_size != 0U)
    memcpy(event_payload(m, index) + TIMER_ENVELOPE_SIZE, payload, payload_size);
  hs = uim_handle_bind(m->handles, s, &handle);
  if (hs != UIM_HANDLE_OK) {
    memset(s, 0, m->stride);
    return hs == UIM_HANDLE_FULL ? UIM_TIMER_FULL :
           hs == UIM_HANDLE_EXHAUSTED ? UIM_TIMER_EXHAUSTED : UIM_TIMER_INTERNAL;
  }
  s->handle = handle;
  *out = handle;
  if (m->next_sequence == UINT64_MAX) m->sequence_exhausted = 1U;
  else ++m->next_sequence;
  m->last_now = now; m->has_now = 1U;
  return UIM_TIMER_OK;
}

uim_timer_status_t uim_timer_cancel(uim_timer_manager_t *m,
                                    uim_timer_handle_t handle) {
  void *object = NULL;
  uim_handle_status_t hs;
  timer_slot_t *s;
  if (m == NULL) return UIM_TIMER_INVALID;
  hs = uim_handle_resolve(m->handles, handle, &object);
  if (hs != UIM_HANDLE_OK) return UIM_TIMER_TOO_LATE;
  s = owned_slot(m, object);
  if (s == NULL) return UIM_TIMER_INVALID_HANDLE;
  if (s->active == 0U || s->handle.instance_domain != handle.instance_domain ||
      s->handle.slot != handle.slot || s->handle.generation != handle.generation)
    return UIM_TIMER_INVALID_HANDLE;
  return retire(m, s);
}

uim_timer_status_t uim_timer_collect_due(uim_timer_manager_t *m,
    uint64_t now, size_t max_events, size_t *out_count, int *out_immediate,
    int *out_valid, uint64_t *out_wake) {
  uim_timer_status_t poisoned;
  size_t sent = 0U, i;
  if (m == NULL || out_count == NULL || out_immediate == NULL ||
      out_valid == NULL || out_wake == NULL) return UIM_TIMER_INVALID;
  *out_count = 0U;
  poisoned = poison_status(m);
  if (poisoned != UIM_TIMER_OK) return poisoned;
  if (m->has_now != 0U && now < m->last_now)
    return UIM_TIMER_CLOCK_REGRESSION;
  if (max_events != 0U) { m->last_now = now; m->has_now = 1U; }
  while (sent < max_events) {
    timer_slot_t *best = NULL;
    size_t best_i = 0U;
    for (i = 0U; i < m->capacity; ++i) {
      timer_slot_t *s = slot_record(m, i);
      if (s->active != 0U && s->deadline <= now &&
          (best == NULL || earlier(s, best))) { best = s; best_i = i; }
    }
    if (best == NULL) break;
    encode_event(event_payload(m, best_i), best,
                 event_payload(m, best_i) + TIMER_ENVELOPE_SIZE);
    {
      uim_event_queue_status_t qs = uim_event_queue_push(m->events,
          best->event_type, event_payload(m, best_i),
          TIMER_ENVELOPE_SIZE + best->payload_size);
      if (qs == UIM_EVENT_QUEUE_FULL) {
        wake_view(m, now, out_immediate, out_valid, out_wake);
        *out_count = sent;
        return UIM_TIMER_QUEUE_FULL;
      }
      if (qs == UIM_EVENT_QUEUE_EXHAUSTED) {
        m->poison = TIMER_POISON_QUEUE;
        *out_count = sent; *out_immediate = 0; *out_valid = 0; *out_wake = 0U;
        return UIM_TIMER_QUEUE_EXHAUSTED;
      }
      if (qs == UIM_EVENT_QUEUE_TOO_LARGE) {
        m->poison = TIMER_POISON_CONFIG;
        *out_count = sent; *out_immediate = 0; *out_valid = 0; *out_wake = 0U;
        return UIM_TIMER_CONFIG_MISMATCH;
      }
      if (qs != UIM_EVENT_QUEUE_OK) {
        *out_count = sent;
        return UIM_TIMER_INTERNAL;
      }
    }
    ++sent;
    if (best->period == 0U || best->ordinal == UINT64_MAX) {
      uim_timer_status_t rs = retire(m, best);
      if (rs != UIM_TIMER_OK) {
        wake_view(m, now, out_immediate, out_valid, out_wake);
        *out_count = sent;
        return rs;
      }
      continue;
    }
    if (best->period > UINT64_MAX - best->deadline) {
      uim_timer_status_t rs = retire(m, best);
      if (rs != UIM_TIMER_OK) {
        wake_view(m, now, out_immediate, out_valid, out_wake);
        *out_count = sent;
        return rs;
      }
      continue;
    }
    best->deadline += best->period;
    ++best->ordinal;
  }
  wake_view(m, now, out_immediate, out_valid, out_wake);
  *out_count = sent;
  return UIM_TIMER_OK;
}

uim_timer_status_t uim_timer_manager_close(uim_timer_manager_t **inout) {
  uim_timer_manager_t *m;
  uim_pool_t *pool;
  void *storage;
  uim_status_t status;
  size_t i;
  if (inout == NULL) return UIM_TIMER_INVALID;
  m = *inout;
  if (m == NULL) return UIM_TIMER_OK;
  for (i = 0U; i < m->capacity; ++i)
    if (slot_record(m, i)->active != 0U) return UIM_TIMER_BUSY;
  pool = m->pool; storage = m;
  status = uim_pool_release(pool, &storage);
  if (status != UIM_OK) return pool_status(status);
  *inout = NULL;
  return pool_status(uim_pool_close(&pool));
}

#ifdef UIM_TIMER_TESTING
int uim_timer_test_schedule_sequence(uim_timer_manager_t *m, uint64_t value) {
  size_t i;
  if (m == NULL || m->sequence_exhausted != 0U || value < m->next_sequence)
    return 0;
  for (i = 0U; i < m->capacity; ++i)
    if (slot_record(m, i)->active != 0U) return 0;
  m->next_sequence = value;
  return 1;
}
int uim_timer_test_expiration_ordinal(uim_timer_manager_t *m,
    uim_timer_handle_t handle, uint64_t value) {
  void *object = NULL;
  timer_slot_t *s;
  if (m == NULL || value == 0U ||
      uim_handle_resolve(m->handles, handle, &object) != UIM_HANDLE_OK) return 0;
  s = owned_slot(m, object);
  if (s == NULL || s->active == 0U ||
      s->handle.instance_domain != handle.instance_domain ||
      s->handle.slot != handle.slot || s->handle.generation != handle.generation)
    return 0;
  s->ordinal = value;
  return 1;
}
#endif
