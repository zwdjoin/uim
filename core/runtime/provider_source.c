#include "event_queue_internal.h"
#include "memory_internal.h"
#include "provider_source_internal.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SOURCE_EVENT_TYPE UINT32_C(0x53524331)
#define SOURCE_TOKEN_SIZE 28U

typedef struct source_slot {
  uim_handle_t handle;
  uim_timer_handle_t timer;
  uim_operation_handle_t operation;
  uint64_t public_sequence, provider_id, source_sequence, next_deadline;
  uint64_t period, trigger_generation;
  uint32_t operation_kind, state, reason;
  size_t template_size;
  unsigned char active, timer_active, operation_active, trigger_active,
      orphaned;
} source_slot_t;

struct uim_provider_source_manager {
  uim_pool_t *pool;
  uim_handle_registry_t *handles;
  uim_timer_manager_t *timers;
  uim_event_queue_t *events;
  uim_operation_manager_t *operations;
  size_t capacity, max_request, max_event_payload;
  size_t slots_offset, template_offset, templates_bytes, total_bytes;
  uint64_t domain, epoch, next_public_sequence, trigger_order;
  size_t trigger_head, trigger_tail, trigger_count;
  unsigned char faulted;
};

static int add_size(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a)
    return 0;
  *out = a + b;
  return 1;
}
static int mul_size(size_t a, size_t b, size_t *out) {
  if (b != 0U && a > SIZE_MAX / b)
    return 0;
  *out = a * b;
  return 1;
}
static int round_size(size_t n, size_t align, size_t *out) {
  size_t rem = n % align;
  return add_size(n, rem == 0U ? 0U : align - rem, out);
}
static source_slot_t *slot_at(uim_provider_source_manager_t *m, size_t i) {
  return (source_slot_t *)(void *)((unsigned char *)m + m->slots_offset +
                                   i * sizeof(source_slot_t));
}
static const source_slot_t *
const_slot_at(const uim_provider_source_manager_t *m, size_t i) {
  return (const source_slot_t *)(const void *)((const unsigned char *)m +
                                               m->slots_offset +
                                               i * sizeof(source_slot_t));
}
static unsigned char *template_at(uim_provider_source_manager_t *m, size_t i) {
  return (unsigned char *)m + m->template_offset + i * m->max_request;
}
static int same_handle(uim_handle_t a, uim_handle_t b) {
  return a.instance_domain == b.instance_domain && a.slot == b.slot &&
         a.generation == b.generation;
}
static int zeros(const uint64_t *p, size_t n) {
  size_t i;
  for (i = 0U; i < n; ++i)
    if (p[i] != 0U)
      return 0;
  return 1;
}
static void put_le(unsigned char *p, uint64_t v, size_t n) {
  size_t i;
  for (i = 0U; i < n; ++i)
    p[i] = (unsigned char)(v >> (i * 8U));
}
static uint64_t get_le(const unsigned char *p, size_t n) {
  uint64_t v = 0U;
  size_t i;
  for (i = 0U; i < n; ++i)
    v |= (uint64_t)p[i] << (i * 8U);
  return v;
}
static size_t next_index(size_t i, size_t capacity) {
  return i + 1U == capacity ? 0U : i + 1U;
}
static int find_free(const uim_provider_source_manager_t *m, size_t *out) {
  size_t i;
  for (i = 0U; i < m->capacity; ++i)
    if (const_slot_at(m, i)->active == 0U) {
      *out = i;
      return 1;
    }
  return 0;
}
static source_slot_t *resolve_id(uim_provider_source_manager_t *m,
                                 const uim_periodic_source_id_v1_t *id,
                                 size_t *out_index) {
  size_t i;
  void *object = NULL;
  if (m == NULL || id == NULL || id->opaque[0] == 0U || id->opaque[1] == 0U)
    return NULL;
  for (i = 0U; i < m->capacity; ++i) {
    source_slot_t *s = slot_at(m, i);
    if (s->active != 0U && s->public_sequence == id->opaque[1] &&
        s->handle.instance_domain == id->opaque[0] &&
        uim_handle_resolve(m->handles, s->handle, &object) == UIM_HANDLE_OK &&
        object == s) {
      if (out_index != NULL)
        *out_index = i;
      return s;
    }
  }
  return NULL;
}
static void encode_token(unsigned char *p, const source_slot_t *s) {
  put_le(p, s->handle.instance_domain, 8U);
  put_le(p + 8U, s->handle.slot, 4U);
  put_le(p + 12U, s->handle.generation, 8U);
  put_le(p + 20U, s->trigger_generation, 8U);
}
static int decode_token(const unsigned char *p, source_slot_t *s,
                        uint64_t *generation) {
  return get_le(p, 8U) == s->handle.instance_domain &&
         get_le(p + 8U, 4U) == s->handle.slot &&
         get_le(p + 12U, 8U) == s->handle.generation &&
         ((*generation = get_le(p + 20U, 8U)), 1);
}
static void maybe_stopped(uim_provider_source_manager_t *m, source_slot_t *s) {
  if (s->state == UIM_PERIODIC_SOURCE_STATE_STOPPING && s->timer_active == 0U &&
      s->operation_active == 0U && s->trigger_active == 0U)
    s->state = UIM_PERIODIC_SOURCE_STATE_STOPPED;
  (void)m;
}

uim_provider_source_status_t
uim_provider_source_open(uim_core_t *owner, uim_handle_registry_t *handles,
                         uim_timer_manager_t *timers, uim_event_queue_t *events,
                         uim_operation_manager_t *operations, size_t capacity,
                         size_t max_request, size_t max_event_payload,
                         uint64_t domain, uint64_t epoch,
                         uim_provider_source_manager_t **out) {
  size_t offset, slot_bytes, trigger_bytes, templates, template_offset, total;
  uim_pool_config_t config;
  uim_pool_t *pool = NULL;
  void *storage = NULL;
  uim_status_t st;
  uim_provider_source_manager_t *m;
  if (out == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  *out = NULL;
  if (owner == NULL || handles == NULL || timers == NULL || events == NULL ||
      operations == NULL || capacity == 0U || max_request == 0U ||
      domain == 0U || epoch == 0U || max_event_payload < 36U)
    return UIM_PROVIDER_SOURCE_INVALID;
  if (!round_size(sizeof(*m), _Alignof(max_align_t), &offset) ||
      !mul_size(capacity, sizeof(source_slot_t), &slot_bytes) ||
      !mul_size(capacity, sizeof(uim_provider_source_trigger_t),
                &trigger_bytes) ||
      !add_size(offset, slot_bytes, &template_offset) ||
      !add_size(template_offset, trigger_bytes, &template_offset) ||
      !round_size(template_offset, _Alignof(max_align_t), &template_offset) ||
      !mul_size(capacity, max_request, &templates) ||
      !add_size(template_offset, templates, &total))
    return UIM_PROVIDER_SOURCE_EXHAUSTED;
  config.capacity = 1U;
  config.object_size = total;
  config.alignment = _Alignof(max_align_t);
  st = uim_pool_open(owner, &config, &pool);
  if (st != UIM_OK)
    return st == UIM_ERR_BUDGET_EXCEEDED ? UIM_PROVIDER_SOURCE_BUDGET
           : st == UIM_ERR_OUT_OF_MEMORY ? UIM_PROVIDER_SOURCE_NO_MEMORY
                                         : UIM_PROVIDER_SOURCE_INTERNAL;
  st = uim_pool_take(pool, &storage);
  if (st != UIM_OK) {
    (void)uim_pool_close(&pool);
    return st == UIM_ERR_BUDGET_EXCEEDED ? UIM_PROVIDER_SOURCE_BUDGET
           : st == UIM_ERR_OUT_OF_MEMORY ? UIM_PROVIDER_SOURCE_NO_MEMORY
                                         : UIM_PROVIDER_SOURCE_INTERNAL;
  }
  memset(storage, 0, total);
  m = storage;
  m->pool = pool;
  m->handles = handles;
  m->timers = timers;
  m->events = events;
  m->operations = operations;
  m->capacity = capacity;
  m->max_request = max_request;
  m->max_event_payload = max_event_payload;
  m->slots_offset = offset;
  m->template_offset = template_offset;
  m->templates_bytes = templates;
  m->total_bytes = total;
  m->domain = domain;
  m->epoch = epoch;
  m->next_public_sequence = 1U;
  *out = m;
  return UIM_PROVIDER_SOURCE_OK;
}

uim_provider_source_status_t
uim_provider_source_preflight_close(const uim_provider_source_manager_t *m) {
  size_t i;
  if (m == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  for (i = 0U; i < m->capacity; ++i)
    if (const_slot_at(m, i)->active != 0U &&
        const_slot_at(m, i)->orphaned == 0U)
      return UIM_PROVIDER_SOURCE_BUSY;
  return UIM_PROVIDER_SOURCE_OK;
}
int uim_provider_source_belongs_to(const uim_provider_source_manager_t *m,
                                   const uim_core_t *owner) {
  return m != NULL && owner != NULL && uim_pool_belongs_to(m->pool, owner);
}
int uim_provider_source_is_faulted(const uim_provider_source_manager_t *m) {
  return m != NULL && m->faulted != 0U;
}
uim_provider_source_status_t
uim_provider_source_close(uim_provider_source_manager_t **inout) {
  uim_provider_source_manager_t *m;
  uim_pool_t *pool;
  void *obj;
  uim_status_t st;
  if (inout == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  m = *inout;
  if (m == NULL)
    return UIM_PROVIDER_SOURCE_OK;
  {
    size_t i;
    for (i = 0U; i < m->capacity; ++i) {
      source_slot_t *s = slot_at(m, i);
      if (s->active != 0U && s->orphaned != 0U) {
        void *object = NULL;
        uim_handle_status_t hs =
            uim_handle_release(m->handles, s->handle, &object);
        if (hs != UIM_HANDLE_OK || object != s)
          return UIM_PROVIDER_SOURCE_INTERNAL;
        memset(template_at(m, i), 0, m->max_request);
        memset(s, 0, sizeof(*s));
      }
    }
  }
  if (uim_provider_source_preflight_close(m) != UIM_PROVIDER_SOURCE_OK)
    return UIM_PROVIDER_SOURCE_BUSY;
  pool = m->pool;
  obj = m;
  st = uim_pool_release(pool, &obj);
  if (st != UIM_OK)
    return UIM_PROVIDER_SOURCE_INTERNAL;
  *inout = NULL;
  st = uim_pool_close(&pool);
  return st == UIM_OK ? UIM_PROVIDER_SOURCE_OK : UIM_PROVIDER_SOURCE_INTERNAL;
}

uim_provider_source_status_t uim_provider_source_start(
    uim_provider_source_manager_t *m, const uim_periodic_source_config_v1_t *c,
    int running, int has_now, uint64_t now, uim_periodic_source_id_v1_t *out) {
  size_t index;
  source_slot_t *s;
  uim_handle_t h;
  uim_timer_handle_t timer;
  uim_handle_status_t hs;
  uim_timer_status_t ts;
  uim_periodic_source_id_v1_t id;
  if (m == NULL || c == NULL || out == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  if (!running || !has_now || c->struct_size != sizeof(*c) ||
      c->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1 || c->flags != 0U ||
      !zeros(c->reserved, 2U) || c->provider_id == 0U || c->period_ns == 0U ||
      c->template_size > m->max_request ||
      (c->template_size != 0U && c->template_bytes == NULL) ||
      c->first_deadline.struct_size != sizeof(c->first_deadline) ||
      c->first_deadline.abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1 ||
      c->first_deadline.time_domain_id != m->domain ||
      c->first_deadline.epoch_id != m->epoch ||
      c->first_deadline.uncertainty_ns != 0U ||
      !zeros(c->first_deadline.reserved, 2U) ||
      c->first_deadline.nanoseconds < now)
    return UIM_PROVIDER_SOURCE_INVALID;
  if (m->max_event_payload < 36U + SOURCE_TOKEN_SIZE)
    return UIM_PROVIDER_SOURCE_CONFIG_MISMATCH;
  if (m->next_public_sequence == 0U || m->next_public_sequence == UINT64_MAX)
    return UIM_PROVIDER_SOURCE_EXHAUSTED;
  if (!find_free(m, &index))
    return UIM_PROVIDER_SOURCE_EXHAUSTED;
  s = slot_at(m, index);
  memset(s, 0, sizeof(*s));
  s->active = 1U;
  s->public_sequence = m->next_public_sequence;
  s->provider_id = c->provider_id;
  s->operation_kind = c->operation_kind;
  s->period = c->period_ns;
  s->next_deadline = c->first_deadline.nanoseconds;
  s->template_size = (size_t)c->template_size;
  s->state = UIM_PERIODIC_SOURCE_STATE_ARMED;
  s->trigger_generation = 1U;
  if (s->template_size != 0U)
    memcpy(template_at(m, index), c->template_bytes, s->template_size);
  hs = uim_handle_bind(m->handles, s, &h);
  if (hs != UIM_HANDLE_OK) {
    memset(s, 0, sizeof(*s));
    return hs == UIM_HANDLE_FULL        ? UIM_PROVIDER_SOURCE_BUSY
           : hs == UIM_HANDLE_EXHAUSTED ? UIM_PROVIDER_SOURCE_EXHAUSTED
                                        : UIM_PROVIDER_SOURCE_INTERNAL;
  }
  s->handle = h;
  {
    unsigned char token[SOURCE_TOKEN_SIZE];
    encode_token(token, s);
    ts = uim_timer_schedule(m->timers, now, s->next_deadline, 0U,
                            SOURCE_EVENT_TYPE, token, sizeof(token), &timer);
  }
  if (ts != UIM_TIMER_OK) {
    void *obj = NULL;
    hs = uim_handle_release(m->handles, h, &obj);
    if (hs != UIM_HANDLE_OK || obj != s) {
      s->state = UIM_PERIODIC_SOURCE_STATE_FAILED;
      s->reason = UIM_PERIODIC_SOURCE_REASON_INTERNAL_INVARIANT;
      s->orphaned = 1U;
      m->faulted = 1U;
      return UIM_PROVIDER_SOURCE_INTERNAL;
    }
    memset(s, 0, sizeof(*s));
    return ts == UIM_TIMER_FULL              ? UIM_PROVIDER_SOURCE_BUSY
           : ts == UIM_TIMER_BUDGET_EXCEEDED ? UIM_PROVIDER_SOURCE_BUDGET
           : ts == UIM_TIMER_NO_MEMORY       ? UIM_PROVIDER_SOURCE_NO_MEMORY
           : ts == UIM_TIMER_EXHAUSTED || ts == UIM_TIMER_OVERFLOW
               ? UIM_PROVIDER_SOURCE_EXHAUSTED
               : UIM_PROVIDER_SOURCE_INVALID;
  }
  s->timer = timer;
  s->timer_active = 1U;
  id.opaque[0] = h.instance_domain;
  id.opaque[1] = s->public_sequence;
  ++m->next_public_sequence;
  *out = id;
  return UIM_PROVIDER_SOURCE_OK;
}

uim_provider_source_status_t
uim_provider_source_stop(uim_provider_source_manager_t *m,
                         const uim_periodic_source_id_v1_t *id) {
  source_slot_t *s = resolve_id(m, id, NULL);
  uim_timer_status_t ts;
  uim_operation_state_t state;
  if (s == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  if (s->state == UIM_PERIODIC_SOURCE_STATE_STOPPED ||
      s->state == UIM_PERIODIC_SOURCE_STATE_FAILED ||
      s->state == UIM_PERIODIC_SOURCE_STATE_EXHAUSTED)
    return UIM_PROVIDER_SOURCE_OK;
  /* STOPPING itself rejects queued work, so the terminal generation value is
     still safe when it can no longer be incremented. */
  if (s->trigger_generation != UINT64_MAX)
    ++s->trigger_generation;
  if (s->timer_active != 0U) {
    ts = uim_timer_cancel(m->timers, s->timer);
    if (ts != UIM_TIMER_OK && ts != UIM_TIMER_TOO_LATE)
      return UIM_PROVIDER_SOURCE_INTERNAL;
    s->timer_active = 0U;
  }
  s->state = UIM_PERIODIC_SOURCE_STATE_STOPPING;
  if (s->operation_active != 0U) {
    if (uim_operation_status(m->operations, s->operation, &state) !=
        UIM_OPERATION_OK)
      return UIM_PROVIDER_SOURCE_INTERNAL;
    if (state == UIM_OPERATION_ACCEPTED || state == UIM_OPERATION_RUNNING) {
      uim_operation_status_t os =
          uim_operation_cancel_request(m->operations, s->operation);
      if (os != UIM_OPERATION_OK && os != UIM_OPERATION_DUPLICATE)
        return UIM_PROVIDER_SOURCE_INTERNAL;
    }
  }
  maybe_stopped(m, s);
  return UIM_PROVIDER_SOURCE_OK;
}

uim_provider_source_status_t
uim_provider_source_status(const uim_provider_source_manager_t *cm,
                           const uim_periodic_source_id_v1_t *id,
                           uim_periodic_source_view_v1_t *out) {
  uim_provider_source_manager_t *m =
      (uim_provider_source_manager_t *)(uintptr_t)cm;
  source_slot_t *s;
  uim_periodic_source_view_v1_t v;
  if (m == NULL || id == NULL || out == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
    return UIM_PROVIDER_SOURCE_ABI_MISMATCH;
  if (!zeros(out->reserved, 2U))
    return UIM_PROVIDER_SOURCE_INVALID;
  s = resolve_id(m, id, NULL);
  if (s == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  memset(&v, 0, sizeof(v));
  v.struct_size = sizeof(v);
  v.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  v.state = s->state;
  v.reason = s->reason;
  v.provider_id = s->provider_id;
  v.source_sequence = s->source_sequence;
  v.next_deadline_ns = s->next_deadline;
  *out = v;
  return UIM_PROVIDER_SOURCE_OK;
}

uim_provider_source_status_t
uim_provider_source_release(uim_provider_source_manager_t *m,
                            const uim_periodic_source_id_v1_t *id) {
  size_t index;
  source_slot_t *s = resolve_id(m, id, &index);
  void *obj = NULL;
  uim_handle_status_t hs;
  if (s == NULL)
    return UIM_PROVIDER_SOURCE_INVALID;
  if ((s->state != UIM_PERIODIC_SOURCE_STATE_STOPPED &&
       s->state != UIM_PERIODIC_SOURCE_STATE_FAILED &&
       s->state != UIM_PERIODIC_SOURCE_STATE_EXHAUSTED) ||
      s->timer_active != 0U || s->operation_active != 0U ||
      s->trigger_active != 0U)
    return UIM_PROVIDER_SOURCE_BUSY;
  hs = uim_handle_release(m->handles, s->handle, &obj);
  if (hs != UIM_HANDLE_OK || obj != s)
    return UIM_PROVIDER_SOURCE_INTERNAL;
  memset(template_at(m, index), 0, m->max_request);
  memset(s, 0, sizeof(*s));
  return UIM_PROVIDER_SOURCE_OK;
}

int uim_provider_source_has_armed(const uim_provider_source_manager_t *m) {
  size_t i;
  if (m == NULL)
    return 0;
  for (i = 0U; i < m->capacity; ++i) {
    const source_slot_t *s = const_slot_at(m, i);
    if (s->active != 0U && s->timer_active != 0U)
      return 1;
  }
  return 0;
}

int uim_provider_source_event_is_internal(
    const uim_provider_source_manager_t *m, const uim_event_view_t *v) {
  (void)m;
  return v != NULL && v->type == SOURCE_EVENT_TYPE;
}

int uim_provider_source_capture_events(uim_provider_source_manager_t *m,
                                       size_t *out_count) {
  size_t captured = 0U;
  unsigned char payload[36U + SOURCE_TOKEN_SIZE];
  if (m == NULL || out_count == NULL)
    return 0;
  for (;;) {
    uim_event_view_t view;
    size_t required = 0U;
    uim_event_queue_status_t qs = uim_event_queue_peek(
        m->events, &view, payload, sizeof(payload), &required);
    if (qs == UIM_EVENT_QUEUE_EMPTY)
      break;
    if (qs != UIM_EVENT_QUEUE_OK)
      return 0;
    if (view.type != SOURCE_EVENT_TYPE)
      break;
    if (required != sizeof(payload) || m->trigger_count == m->capacity)
      return 0;
    qs = uim_event_queue_pop(m->events, &view, payload, sizeof(payload),
                             &required);
    if (qs != UIM_EVENT_QUEUE_OK)
      return 0;
    {
      size_t i;
      source_slot_t *s = NULL;
      uint64_t generation = 0U;
      for (i = 0U; i < m->capacity; ++i) {
        source_slot_t *candidate = slot_at(m, i);
        if (candidate->active != 0U &&
            decode_token(payload + 36U, candidate, &generation)) {
          s = candidate;
          break;
        }
      }
      if (s == NULL)
        return 0;
      s->timer_active = 0U;
      if (m->trigger_order == UINT64_MAX) {
        s->state = UIM_PERIODIC_SOURCE_STATE_EXHAUSTED;
        s->reason = UIM_PERIODIC_SOURCE_REASON_SEQUENCE_EXHAUSTED;
        continue;
      }
      {
        uim_provider_source_trigger_t *t =
            (uim_provider_source_trigger_t
                 *)(void *)((unsigned char *)m + m->slots_offset +
                            m->capacity * sizeof(source_slot_t) +
                            m->trigger_tail *
                                sizeof(uim_provider_source_trigger_t));
        t->slot = 0U;
        for (i = 0U; i < m->capacity; ++i)
          if (slot_at(m, i) == s) {
            t->slot = i;
            break;
          }
        t->generation = generation;
        t->due_ns = s->next_deadline;
        t->order = ++m->trigger_order;
        s->trigger_active = 1U;
        m->trigger_tail = next_index(m->trigger_tail, m->capacity);
        ++m->trigger_count;
        ++captured;
      }
    }
  }
  *out_count = captured;
  return 1;
}

int uim_provider_source_process(uim_provider_source_manager_t *m,
                                uint64_t *submit_sequence, uint64_t now,
                                size_t *budget, int *more_work,
                                int allow_admit) {
  size_t attempted = 0U, initial_budget;
  if (m == NULL || submit_sequence == NULL || budget == NULL ||
      more_work == NULL)
    return 0;
  *more_work = 0;
  initial_budget = *budget;
  while (m->trigger_count != 0U && attempted < *budget) {
    uim_provider_source_trigger_t *t =
        (uim_provider_source_trigger_t
             *)(void *)((unsigned char *)m + m->slots_offset +
                        m->capacity * sizeof(source_slot_t) +
                        m->trigger_head *
                            sizeof(uim_provider_source_trigger_t));
    size_t index = t->slot;
    source_slot_t *s;
    uint64_t generation = t->generation;
    if (index >= m->capacity)
      return 0;
    s = slot_at(m, index);
    m->trigger_head = next_index(m->trigger_head, m->capacity);
    --m->trigger_count;
    if (s->active == 0U || s->trigger_active == 0U ||
        s->trigger_generation != generation ||
        s->state != UIM_PERIODIC_SOURCE_STATE_ARMED) {
      ++attempted;
      s->trigger_active = 0U;
      maybe_stopped(m, s);
      continue;
    }
    if (!allow_admit) {
      m->trigger_head =
          m->trigger_head == 0U ? m->capacity - 1U : m->trigger_head - 1U;
      ++m->trigger_count;
      *more_work = 2;
      break;
    }
    ++attempted;
    if (s->source_sequence == UINT64_MAX || *submit_sequence == UINT64_MAX) {
      s->state = UIM_PERIODIC_SOURCE_STATE_EXHAUSTED;
      s->reason = UIM_PERIODIC_SOURCE_REASON_SEQUENCE_EXHAUSTED;
      s->trigger_active = 0U;
      continue;
    }
    {
      uim_operation_handle_t operation;
      uim_operation_status_t os = uim_operation_submit_provider(
          m->operations, s->provider_id, s->operation_kind,
          *submit_sequence + 1U, template_at(m, index), s->template_size,
          &operation);
      if (os == UIM_OPERATION_FULL || os == UIM_OPERATION_COMPLETION_FULL) {
        /* Retain the oldest trigger; the next positive-budget Poll retries it.
         */
        m->trigger_head =
            m->trigger_head == 0U ? m->capacity - 1U : m->trigger_head - 1U;
        t = (uim_provider_source_trigger_t
                 *)(void *)((unsigned char *)m + m->slots_offset +
                            m->capacity * sizeof(source_slot_t) +
                            m->trigger_head *
                                sizeof(uim_provider_source_trigger_t));
        t->slot = index;
        t->generation = generation;
        t->due_ns = s->next_deadline;
        t->order = ++m->trigger_order;
        ++m->trigger_count;
        *more_work = 2;
        break;
      }
      if (os != UIM_OPERATION_OK) {
        s->state = UIM_PERIODIC_SOURCE_STATE_FAILED;
        s->reason = os == UIM_OPERATION_EXHAUSTED
                        ? UIM_PERIODIC_SOURCE_REASON_SEQUENCE_EXHAUSTED
                        : UIM_PERIODIC_SOURCE_REASON_INTERNAL_INVARIANT;
        s->trigger_active = 0U;
        continue;
      }
      ++*submit_sequence;
      ++s->source_sequence;
      s->operation = operation;
      s->operation_active = 1U;
      s->trigger_active = 0U;
      (void)now;
    }
  }
  if (attempted != 0U)
    *budget -= attempted;
  if (*more_work == 0 && m->trigger_count != 0U &&
      attempted == initial_budget && initial_budget != 0U)
    *more_work = 1;
  return 1;
}

void uim_provider_source_completion_consumed(uim_provider_source_manager_t *m,
                                             uim_operation_handle_t operation,
                                             uint32_t terminal_state,
                                             uint64_t now) {
  size_t i;
  for (i = 0U; i < m->capacity; ++i) {
    source_slot_t *s = slot_at(m, i);
    if (s->active == 0U || s->operation_active == 0U ||
        !same_handle(s->operation, operation))
      continue;
    s->operation_active = 0U;
    memset(&s->operation, 0, sizeof(s->operation));
    if (s->state == UIM_PERIODIC_SOURCE_STATE_STOPPING) {
      maybe_stopped(m, s);
      return;
    }
    if (s->state != UIM_PERIODIC_SOURCE_STATE_ARMED)
      return;
    if (terminal_state != UIM_OPERATION_STATE_SUCCEEDED) {
      s->state = UIM_PERIODIC_SOURCE_STATE_FAILED;
      s->reason = UIM_PERIODIC_SOURCE_REASON_PROVIDER_FAILURE;
      return;
    }
    if (s->period > UINT64_MAX - now) {
      s->state = UIM_PERIODIC_SOURCE_STATE_EXHAUSTED;
      s->reason = UIM_PERIODIC_SOURCE_REASON_TIME_OVERFLOW;
      return;
    }
    s->next_deadline = now + s->period;
    {
      uim_timer_handle_t timer;
      unsigned char token[SOURCE_TOKEN_SIZE];
      uim_timer_status_t ts;
      encode_token(token, s);
      ts = uim_timer_schedule(m->timers, now, s->next_deadline, 0U,
                              SOURCE_EVENT_TYPE, token, sizeof(token), &timer);
      if (ts == UIM_TIMER_OK) {
        s->timer = timer;
        s->timer_active = 1U;
      } else {
        s->state = UIM_PERIODIC_SOURCE_STATE_EXHAUSTED;
        s->reason = ts == UIM_TIMER_EXHAUSTED || ts == UIM_TIMER_OVERFLOW
                        ? UIM_PERIODIC_SOURCE_REASON_SEQUENCE_EXHAUSTED
                        : UIM_PERIODIC_SOURCE_REASON_INTERNAL_INVARIANT;
      }
    }
    return;
  }
}
