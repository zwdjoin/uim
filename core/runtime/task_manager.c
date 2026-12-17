#include "task_manager_internal.h"

#include "core_runtime_internal.h"
#include "memory_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define TASK_TIMER_EVENT_TYPE UINT32_C(0x54534b31)
#define TASK_TIMER_PAYLOAD_SIZE 16U

typedef struct task_slot {
  uim_task_id_v1_t id;
  uim_capability_id_v1_t capability_id;
  uim_operation_id_v1_t operation_id;
  uint32_t task_kind, required_capability_kind, operation_kind;
  uint32_t state, terminal_state;
  uint64_t state_version, deadline_ns;
  uint64_t remote_request_id, remote_session_generation;
  uim_timer_handle_t timer;
  uint8_t remote_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES];
  uint8_t remote_result[UIM_CORE_REMOTE_CAPABILITY_RESULT_BYTES_V1];
  uint32_t remote_result_size;
  size_t description_size;
  unsigned char active, has_operation, completion_consumed, timer_active,
      timed_out, has_remote, remote_response_ready, remote_result_consumed;
} task_slot_t;

struct uim_task_manager {
  uim_pool_t *pool;
  uim_core_t *owner;
  uim_handle_registry_t *handles;
  uim_capability_registry_t *capabilities;
  uim_operation_manager_t *operations;
  uim_timer_manager_t *timers;
  uim_event_queue_t *events;
  size_t capacity, max_description, slots_offset, slot_stride, live;
  size_t max_timer_payload;
  uint64_t domain, next_sequence, time_domain, epoch;
};

static int add_size(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a) return 0;
  *out = a + b; return 1;
}
static int round_size(size_t n, size_t a, size_t *out) {
  const size_t rem = n % a;
  return add_size(n, rem == 0U ? 0U : a - rem, out);
}
static int mul_size(size_t a, size_t b, size_t *out) {
  if (b != 0U && a > SIZE_MAX / b) return 0;
  *out = a * b; return 1;
}
static task_slot_t *slot_at(uim_task_manager_t *m, size_t i) {
  return (task_slot_t *)(void *)((unsigned char *)m + m->slots_offset +
                                 i * m->slot_stride);
}
static const task_slot_t *const_slot_at(const uim_task_manager_t *m, size_t i) {
  return (const task_slot_t *)(const void *)((const unsigned char *)m +
      m->slots_offset + i * m->slot_stride);
}
static unsigned char *description_at(uim_task_manager_t *m, size_t i) {
  return (unsigned char *)slot_at(m, i) + sizeof(task_slot_t);
}
static const unsigned char *const_description_at(const uim_task_manager_t *m,
                                                  size_t i) {
  return (const unsigned char *)const_slot_at(m, i) + sizeof(task_slot_t);
}
static int id_equal(const uim_task_id_v1_t *a, const uim_task_id_v1_t *b) {
  return a->opaque[0] == b->opaque[0] && a->opaque[1] == b->opaque[1];
}
static task_slot_t *find(uim_task_manager_t *m, const uim_task_id_v1_t *id,
                         size_t *out_index) {
  size_t i;
  if (m == NULL || id == NULL || id->opaque[0] != m->domain ||
      id->opaque[1] == 0U) return NULL;
  for (i = 0U; i < m->capacity; ++i) {
    task_slot_t *s = slot_at(m, i);
    if (s->active != 0U && id_equal(&s->id, id)) {
      if (out_index != NULL) *out_index = i;
      return s;
    }
  }
  return NULL;
}
static uint32_t map_operation_state(uim_operation_state_t s) {
  switch (s) {
  case UIM_OPERATION_ACCEPTED: return UIM_CORE_TASK_STATE_SUBMITTED;
  case UIM_OPERATION_RUNNING: return UIM_CORE_TASK_STATE_RUNNING;
  case UIM_OPERATION_CANCEL_REQUESTED: return UIM_CORE_TASK_STATE_CANCEL_REQUESTED;
  case UIM_OPERATION_OUTCOME_UNKNOWN: return UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
  case UIM_OPERATION_COMPLETED: return UIM_CORE_TASK_STATE_SUCCEEDED;
  case UIM_OPERATION_FAILED: return UIM_CORE_TASK_STATE_FAILED;
  case UIM_OPERATION_CANCELLED: return UIM_CORE_TASK_STATE_CANCELLED;
  default: return UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
  }
}
static int capability_supports(const uim_capability_view_v1_t *view,
                               uint32_t operation_kind) {
  uint32_t i;
  for (i = 0U; i < view->operation_kind_count; ++i)
    if (view->operation_kinds[i] == operation_kind) return 1;
  return 0;
}
static int reference_supports(const uim_remote_capability_reference_v1_t *ref,
                              uint32_t operation_kind) {
  uint32_t i;
  for (i = 0U; i < ref->operation_kind_count; ++i)
    if (ref->operation_kinds[i] == operation_kind) return 1;
  return 0;
}
static int id_less(const uint8_t *a, const uint8_t *b) {
  return memcmp(a, b, UIM_CORE_IDENTITY_DEVICE_ID_BYTES) < 0;
}
static int zero_words(const uint64_t *words, size_t count) {
  size_t i;
  for (i = 0U; i < count; ++i) if (words[i] != 0U) return 0;
  return 1;
}
static uint64_t read_le(const unsigned char *p, size_t n) {
  uint64_t value = 0U;
  size_t i;
  for (i = 0U; i < n; ++i) value |= (uint64_t)p[i] << (8U * i);
  return value;
}
static int same_timer(uim_timer_handle_t a, uim_timer_handle_t b) {
  return a.instance_domain == b.instance_domain && a.slot == b.slot &&
         a.generation == b.generation;
}
static uim_status_t set_state(task_slot_t *s, uint32_t state) {
  if (s->state == state) return UIM_OK;
  if (s->state_version == UINT64_MAX) return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  s->state = state;
  ++s->state_version;
  return UIM_OK;
}
static uim_status_t map_timer_status(uim_timer_status_t status) {
  switch (status) {
  case UIM_TIMER_OK: return UIM_OK;
  case UIM_TIMER_FULL: return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  case UIM_TIMER_EXHAUSTED:
  case UIM_TIMER_OVERFLOW: return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  case UIM_TIMER_BUDGET_EXCEEDED: return UIM_ERR_BUDGET_EXCEEDED;
  case UIM_TIMER_NO_MEMORY: return UIM_ERR_OUT_OF_MEMORY;
  case UIM_TIMER_TOO_LATE:
  case UIM_TIMER_BUSY: return UIM_ERR_BUSY;
  case UIM_TIMER_INVALID: return UIM_ERR_INVALID_ARGUMENT;
  default: return UIM_ERR_INTERNAL;
  }
}

uim_status_t uim_task_manager_open(uim_core_t *owner,
    uim_handle_registry_t *handles, uim_capability_registry_t *capabilities,
    uim_operation_manager_t *operations, uim_timer_manager_t *timers,
    uim_event_queue_t *events, size_t capacity, size_t max_description,
    size_t max_timer_payload, uint64_t time_domain, uint64_t epoch,
    uim_task_manager_t **out) {
  size_t slots_offset, body, stride, slots_bytes, total;
  uim_pool_config_t pc;
  uim_pool_t *pool = NULL;
  void *storage = NULL;
  uim_status_t status;
  uim_task_manager_t *m;
  if (out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  *out = NULL;
  if (owner == NULL || handles == NULL || capabilities == NULL ||
      operations == NULL || timers == NULL || events == NULL ||
      capacity == 0U || max_description == 0U || time_domain == 0U ||
      epoch == 0U ||
      !uim_handle_registry_belongs_to(handles, owner) ||
      !uim_capability_registry_belongs_to(capabilities, owner) ||
      !uim_operation_manager_belongs_to(operations, owner) ||
      !uim_timer_manager_belongs_to(timers, owner) ||
      !uim_event_queue_belongs_to(events, owner) ||
      !round_size(sizeof(*m), _Alignof(max_align_t), &slots_offset) ||
      !add_size(sizeof(task_slot_t), max_description, &body) ||
      !round_size(body, _Alignof(max_align_t), &stride) ||
      !mul_size(capacity, stride, &slots_bytes) ||
      !add_size(slots_offset, slots_bytes, &total))
    return UIM_ERR_INVALID_ARGUMENT;
  pc.capacity = 1U; pc.object_size = total; pc.alignment = _Alignof(max_align_t);
  status = uim_pool_open(owner, &pc, &pool);
  if (status != UIM_OK) return status;
  status = uim_pool_take(pool, &storage);
  if (status != UIM_OK) { (void)uim_pool_close(&pool); return status; }
  memset(storage, 0, total);
  m = (uim_task_manager_t *)storage;
  m->pool = pool; m->owner = owner; m->handles = handles;
  m->capabilities = capabilities; m->operations = operations;
  m->timers = timers; m->events = events;
  m->capacity = capacity; m->max_description = max_description;
  m->max_timer_payload = max_timer_payload;
  m->slots_offset = slots_offset; m->slot_stride = stride;
  m->time_domain = time_domain; m->epoch = epoch;
  m->next_sequence = 1U;
  if (uim_handle_registry_new_id_domain(&m->domain) != UIM_HANDLE_OK) {
    void *obj = m; (void)uim_pool_release(pool, &obj); (void)uim_pool_close(&pool);
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  }
  *out = m;
  return UIM_OK;
}

int uim_task_manager_belongs_to(const uim_task_manager_t *m,
                                const uim_core_t *owner) {
  return m != NULL && owner != NULL && m->owner == owner &&
      uim_pool_belongs_to(m->pool, owner) &&
      uim_handle_registry_belongs_to(m->handles, owner) &&
      uim_capability_registry_belongs_to(m->capabilities, owner) &&
      uim_operation_manager_belongs_to(m->operations, owner) &&
      uim_timer_manager_belongs_to(m->timers, owner) &&
      uim_event_queue_belongs_to(m->events, owner);
}

uim_status_t uim_task_manager_preflight_close(const uim_task_manager_t *m) {
  return m != NULL && m->live == 0U ? UIM_OK : UIM_ERR_BUSY;
}

uim_status_t uim_task_manager_close(uim_task_manager_t **inout) {
  uim_task_manager_t *m;
  uim_pool_t *pool;
  void *storage;
  uim_status_t s;
  if (inout == NULL) return UIM_ERR_INVALID_ARGUMENT;
  m = *inout;
  if (m == NULL) return UIM_OK;
  if (uim_task_manager_preflight_close(m) != UIM_OK) return UIM_ERR_BUSY;
  pool = m->pool; storage = m;
  s = uim_pool_release(pool, &storage);
  if (s != UIM_OK) return s;
  *inout = NULL;
  return uim_pool_close(&pool);
}

uim_status_t uim_task_submit(uim_task_manager_t *m, uim_core_runtime_t *runtime,
    const uim_task_descriptor_v1_t *d, uim_task_id_v1_t *out) {
  size_t i;
  task_slot_t *s;
  uim_task_id_v1_t id;
  uim_timer_handle_t timer;
  int has_deadline;
  uint64_t now_ns;
  uim_timer_status_t timer_status;
  if (m == NULL || runtime == NULL || d == NULL || out == NULL ||
      d->struct_size != sizeof(*d) || d->abi_version != UIM_CORE_TASK_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (d->task_kind == 0U || d->required_capability_kind == 0U ||
      d->operation_kind == 0U ||
      (d->flags & ~UIM_CORE_TASK_FLAG_DEADLINE_VALID) != 0U ||
      (d->description_size != 0U && d->description == NULL) ||
      d->description_size > m->max_description ||
      d->reserved[0] != 0U || d->reserved[1] != 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  has_deadline = (d->flags & UIM_CORE_TASK_FLAG_DEADLINE_VALID) != 0U;
  if (has_deadline) {
    if (d->deadline.struct_size != sizeof(d->deadline) ||
        d->deadline.abi_version != UIM_CORE_RUNTIME_ABI_VERSION_1)
      return UIM_ERR_ABI_MISMATCH;
    if (d->deadline.time_domain_id != m->time_domain ||
        d->deadline.epoch_id != m->epoch)
      return UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH;
    if (d->deadline.uncertainty_ns != 0U ||
        d->deadline.reserved[0] != 0U || d->deadline.reserved[1] != 0U ||
        m->max_timer_payload < TASK_TIMER_PAYLOAD_SIZE)
      return UIM_ERR_INVALID_ARGUMENT;
  } else if (d->deadline.struct_size != 0U || d->deadline.abi_version != 0U ||
      d->deadline.time_domain_id != 0U || d->deadline.epoch_id != 0U ||
      d->deadline.nanoseconds != 0U || d->deadline.uncertainty_ns != 0U ||
      d->deadline.reserved[0] != 0U || d->deadline.reserved[1] != 0U) {
    return UIM_ERR_INVALID_ARGUMENT;
  }
  if (m->live == m->capacity) return UIM_CORE_RUNTIME_ERR_QUEUE_FULL;
  if (m->next_sequence == 0U || m->next_sequence == UINT64_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  for (i = 0U; i < m->capacity; ++i) if (slot_at(m, i)->active == 0U) break;
  if (i == m->capacity) return UIM_ERR_INTERNAL;
  id.opaque[0] = m->domain; id.opaque[1] = m->next_sequence;
  if (has_deadline) {
    now_ns = runtime->has_now != 0U ? runtime->last_now : 0U;
    if (d->deadline.nanoseconds < now_ns) return UIM_ERR_INVALID_ARGUMENT;
    timer_status = uim_timer_schedule(m->timers, now_ns,
        d->deadline.nanoseconds, 0U, TASK_TIMER_EVENT_TYPE, &id, sizeof(id),
        &timer);
    if (timer_status != UIM_TIMER_OK) return map_timer_status(timer_status);
  }
  s = slot_at(m, i);
  memset(s, 0, m->slot_stride);
  ++m->next_sequence;
  s->id = id; s->task_kind = d->task_kind;
  s->required_capability_kind = d->required_capability_kind;
  s->operation_kind = d->operation_kind;
  s->description_size = (size_t)d->description_size;
  s->state = UIM_CORE_TASK_STATE_QUEUED; s->state_version = 1U; s->active = 1U;
  if (has_deadline) {
    s->deadline_ns = d->deadline.nanoseconds;
    s->timer = timer;
    s->timer_active = 1U;
  }
  if (s->description_size != 0U)
    memcpy(description_at(m, i), d->description, s->description_size);
  ++m->live;
  *out = id;
  return UIM_OK;
}

uim_status_t uim_task_query(uim_task_manager_t *m, const uim_task_id_v1_t *id,
                            uim_task_view_v1_t *out) {
  task_slot_t *s;
  uim_task_view_v1_t view;
  uim_operation_handle_t operation;
  uim_operation_state_t operation_state;
  uim_operation_status_t os;
  if (m == NULL || id == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_TASK_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out->reserved[0] != 0U || out->reserved[1] != 0U ||
      out->reserved0 != 0U || out->flags != 0U) return UIM_ERR_INVALID_ARGUMENT;
  s = find(m, id, NULL);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (s->has_operation != 0U && s->completion_consumed == 0U) {
    if (!uim_operation_handle_from_public_id(m->operations,
          s->operation_id.opaque[0], s->operation_id.opaque[1], &operation))
      return UIM_ERR_INTERNAL;
    os = uim_operation_status(m->operations, operation, &operation_state);
    if (os != UIM_OPERATION_OK) return UIM_ERR_INTERNAL;
  }
  memset(&view, 0, sizeof(view));
  view.struct_size = sizeof(view); view.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  view.state = s->completion_consumed != 0U ? s->terminal_state : s->state;
  if (s->has_remote != 0U && s->remote_response_ready != 0U)
    view.state = s->terminal_state;
  if (s->has_operation != 0U && s->completion_consumed == 0U) {
    view.state = map_operation_state(operation_state);
    if (s->timed_out != 0U && view.state == UIM_CORE_TASK_STATE_CANCELLED)
      view.state = UIM_CORE_TASK_STATE_EXPIRED;
  }
  {
    const uim_status_t state_status = set_state(s, view.state);
    if (state_status != UIM_OK) return state_status;
  }
  view.task_kind = s->task_kind;
  view.required_capability_kind = s->required_capability_kind;
  view.operation_kind = s->operation_kind;
  view.id = s->id; view.capability_id = s->capability_id;
  view.operation_id = s->operation_id;
  view.description_size = (uint64_t)s->description_size;
  view.state_version = s->state_version;
  *out = view;
  return UIM_OK;
}

uim_status_t uim_task_description_read(const uim_task_manager_t *m,
    const uim_task_id_v1_t *id, void *buffer, size_t capacity, size_t *required) {
  size_t i;
  task_slot_t *s;
  if (m == NULL || id == NULL || required == NULL ||
      (buffer == NULL && capacity != 0U)) return UIM_ERR_INVALID_ARGUMENT;
  s = find((uim_task_manager_t *)(void *)m, id, &i);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  *required = s->description_size;
  if (capacity < s->description_size) return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  if (s->description_size != 0U)
    memcpy(buffer, const_description_at(m, i), s->description_size);
  return UIM_OK;
}

uim_status_t uim_task_dispatch_local(uim_task_manager_t *m,
    uim_core_runtime_t *runtime, const uim_task_id_v1_t *id) {
  size_t i, capability_count, index;
  task_slot_t *task;
  uim_core_state_t core_state;
  if (m == NULL || runtime == NULL || id == NULL) return UIM_ERR_INVALID_ARGUMENT;
  task = find(m, id, &i);
  if (task == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (task->state != UIM_CORE_TASK_STATE_QUEUED || task->has_operation != 0U)
    return UIM_ERR_INVALID_STATE;
  if (uim_core_get_state(m->owner, &core_state) != UIM_OK ||
      core_state != UIM_STATE_RUNNING) return UIM_ERR_INVALID_STATE;
  if (task->timer_active != 0U && task->deadline_ns <=
      (runtime->has_now != 0U ? runtime->last_now : 0U)) {
    const uim_timer_status_t timer_status =
        uim_timer_cancel(m->timers, task->timer);
    if (timer_status == UIM_TIMER_TOO_LATE) return UIM_ERR_BUSY;
    if (timer_status != UIM_TIMER_OK) return map_timer_status(timer_status);
    task->timer_active = 0U;
    if (set_state(task, UIM_CORE_TASK_STATE_EXPIRED) != UIM_OK)
      return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
    return UIM_ERR_INVALID_STATE;
  }
  if (task->state_version == UINT64_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  capability_count = uim_capability_registry_count(m->capabilities);
  for (index = 0U; index < capability_count; ++index) {
    uim_capability_id_v1_t capability_id;
    uim_capability_view_v1_t view;
    uim_operation_id_v1_t operation_id = {{0U, 0U}};
    uim_status_t status;
    memset(&view, 0, sizeof(view));
    view.struct_size = sizeof(view);
    view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
    status = uim_capability_registry_at(m->capabilities, index,
                                        &capability_id, &view);
    if (status != UIM_OK) return status;
    if (view.capability_kind != task->required_capability_kind ||
        !capability_supports(&view, task->operation_kind)) continue;
    status = uim_core_runtime_operation_submit(runtime, view.logical_provider_id,
        task->operation_kind, const_description_at(m, i),
        (uint64_t)task->description_size, &operation_id);
    if (status != UIM_OK) return status;
    task->capability_id = capability_id;
    task->operation_id = operation_id;
    task->has_operation = 1U;
    (void)set_state(task, UIM_CORE_TASK_STATE_SUBMITTED);
    return UIM_OK;
  }
  return UIM_CAPABILITY_ERR_NOT_FOUND;
}

uim_status_t uim_task_assign_remote(uim_task_manager_t *m,
    uim_core_runtime_t *runtime, const uim_task_id_v1_t *id,
    const uim_time_point_v1_t *now, uim_task_assignment_v1_t *out) {
  task_slot_t *task;
  size_t ci, ri;
  uint64_t cap_count64, resource_count64;
  uint64_t best_free_slots = 0U;
  uint64_t best_memory = 0U, best_token = UINT64_MAX;
  uim_remote_capability_reference_v1_t best_ref;
  uim_core_resource_cache_entry_v1_t candidate_resource;
  int found = 0;
  uim_status_t status;
  uim_core_state_t core_state;
  if (m == NULL || runtime == NULL || id == NULL || now == NULL || out == NULL)
    return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_TASK_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out->reserved0 != 0U || !zero_words(out->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  task = find(m, id, NULL);
  if (task == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (task->state != UIM_CORE_TASK_STATE_QUEUED || task->has_operation != 0U ||
      task->has_remote != 0U) return UIM_ERR_INVALID_STATE;
  if (task->description_size != 0U) return UIM_CORE_TASK_ERR_NO_ELIGIBLE_PEER;
  if (runtime->remote_capabilities == NULL || runtime->resources == NULL ||
      runtime->has_now == 0U || now->time_domain_id != runtime->domain ||
      now->epoch_id != runtime->epoch || now->uncertainty_ns != 0U ||
      now->nanoseconds < runtime->last_now)
    return UIM_ERR_INVALID_STATE;
  if (uim_core_get_state(m->owner, &core_state) != UIM_OK ||
      core_state != UIM_STATE_RUNNING) return UIM_ERR_INVALID_STATE;
  if (task->timer_active != 0U && task->deadline_ns <= now->nanoseconds) {
    const uim_timer_status_t ts = uim_timer_cancel(m->timers, task->timer);
    if (ts != UIM_TIMER_OK) return ts == UIM_TIMER_TOO_LATE
        ? UIM_ERR_BUSY : map_timer_status(ts);
    task->timer_active = 0U;
    if (set_state(task, UIM_CORE_TASK_STATE_EXPIRED) != UIM_OK)
      return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
    return UIM_ERR_INVALID_STATE;
  }
  if (task->state_version == UINT64_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  status = uim_remote_capability_cache_count(runtime, runtime->remote_capabilities,
      now, &cap_count64);
  if (status != UIM_OK) return status;
  status = uim_resource_cache_count(runtime, runtime->resources, now,
      &resource_count64);
  if (status != UIM_OK) return status;
  if (cap_count64 > SIZE_MAX || resource_count64 > SIZE_MAX)
    return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
  memset(&best_ref, 0, sizeof(best_ref));
  memset(&candidate_resource, 0, sizeof(candidate_resource));
  for (ci = 0U; (uint64_t)ci < cap_count64; ++ci) {
    uim_core_remote_capability_cache_entry_v1_t ce;
    uint64_t pending_for_peer = 0U;
    size_t matching_resource = SIZE_MAX;
    uint64_t free_slots;
    memset(&ce, 0, sizeof(ce));
    ce.struct_size = sizeof(ce);
    ce.abi_version = UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1;
    status = uim_remote_capability_cache_at(runtime, runtime->remote_capabilities,
        now, (uint64_t)ci, &ce);
    if (status != UIM_OK) return status;
    if (ce.availability != UIM_CORE_REMOTE_CAPABILITY_AVAILABILITY_LAST_CONFIRMED_V1 ||
        ce.reference.capability_kind != task->required_capability_kind ||
        !reference_supports(&ce.reference, task->operation_kind)) continue;
    for (ri = 0U; (uint64_t)ri < resource_count64; ++ri) {
      uim_core_resource_cache_entry_v1_t re;
      memset(&re, 0, sizeof(re));
      re.struct_size = sizeof(re);
      re.abi_version = UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1;
      status = uim_resource_cache_at(runtime, runtime->resources, now,
                                     (uint64_t)ri, &re);
      if (status != UIM_OK) return status;
      if (re.availability == UIM_CORE_RESOURCE_AVAILABILITY_LAST_CONFIRMED_V1 &&
          re.session_generation == ce.reference.session_generation &&
          memcmp(re.device_id, ce.reference.device_id,
                 UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0 &&
          re.snapshot.runtime_state == UIM_STATE_RUNNING &&
          re.snapshot.memory_available_bytes > 0U &&
          re.snapshot.operation_capacity > re.snapshot.active_operations &&
          re.snapshot.completion_capacity > re.snapshot.reserved_completion_slots) {
        matching_resource = ri;
        break;
      }
    }
    if (matching_resource == SIZE_MAX) continue;
    memset(&candidate_resource, 0, sizeof(candidate_resource));
    candidate_resource.struct_size = sizeof(candidate_resource);
    candidate_resource.abi_version = UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1;
    status = uim_resource_cache_at(runtime, runtime->resources, now,
                                   (uint64_t)matching_resource,
                                   &candidate_resource);
    if (status != UIM_OK) return status;
    for (ri = 0U; ri < m->capacity; ++ri) {
      const task_slot_t *other = const_slot_at(m, ri);
      if (other->active != 0U && other->has_remote != 0U &&
          other->completion_consumed == 0U &&
          memcmp(other->remote_device_id, ce.reference.device_id,
                 UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0)
        ++pending_for_peer;
    }
    if (candidate_resource.snapshot.operation_capacity <=
        candidate_resource.snapshot.active_operations) continue;
    free_slots = candidate_resource.snapshot.operation_capacity -
                 candidate_resource.snapshot.active_operations;
    if (pending_for_peer >= free_slots) continue;
    free_slots -= pending_for_peer;
    if (!found || free_slots > best_free_slots ||
        (free_slots == best_free_slots &&
         candidate_resource.snapshot.memory_available_bytes > best_memory) ||
        (free_slots == best_free_slots &&
         candidate_resource.snapshot.memory_available_bytes == best_memory &&
         (id_less(ce.reference.device_id, best_ref.device_id) ||
          (memcmp(ce.reference.device_id, best_ref.device_id,
                  UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0 &&
           ce.reference.remote_token < best_token)))) {
      found = 1;
      best_ref = ce.reference;
      best_free_slots = free_slots;
      best_memory = candidate_resource.snapshot.memory_available_bytes;
      best_token = ce.reference.remote_token;
    }
  }
  if (!found) return UIM_CORE_TASK_ERR_NO_ELIGIBLE_PEER;
  {
    uint64_t request_id = 0U;
    status = uim_remote_capability_invoke(runtime, runtime->remote_capabilities,
        &best_ref, task->operation_kind, now, &request_id);
    if (status != UIM_OK) return status;
    task->has_remote = 1U;
    task->remote_request_id = request_id;
    task->remote_session_generation = best_ref.session_generation;
    memcpy(task->remote_device_id, best_ref.device_id,
           UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
    status = set_state(task, UIM_CORE_TASK_STATE_SUBMITTED);
    if (status != UIM_OK) return status;
  }
  memset(out, 0, sizeof(*out));
  out->struct_size = sizeof(*out);
  out->abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  out->state = task->state;
  out->task_id = task->id;
  memcpy(out->device_id, task->remote_device_id,
         UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  out->session_generation = task->remote_session_generation;
  out->remote_request_id = task->remote_request_id;
  return UIM_OK;
}

uim_status_t uim_task_assignment_query(const uim_task_manager_t *m,
    const uim_task_id_v1_t *id, uim_task_assignment_v1_t *out) {
  const task_slot_t *s;
  if (m == NULL || id == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  if (out->struct_size != sizeof(*out) ||
      out->abi_version != UIM_CORE_TASK_ABI_VERSION_1)
    return UIM_ERR_ABI_MISMATCH;
  if (out->reserved0 != 0U || !zero_words(out->reserved, 2U))
    return UIM_ERR_INVALID_ARGUMENT;
  s = find((uim_task_manager_t *)(void *)m, id, NULL);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (s->has_remote == 0U) return UIM_CORE_RUNTIME_ERR_EMPTY;
  memset(out, 0, sizeof(*out));
  out->struct_size = sizeof(*out);
  out->abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  out->state = s->remote_response_ready != 0U ? s->terminal_state : s->state;
  out->task_id = s->id;
  memcpy(out->device_id, s->remote_device_id,
         UIM_CORE_IDENTITY_DEVICE_ID_BYTES);
  out->session_generation = s->remote_session_generation;
  out->remote_request_id = s->remote_request_id;
  return UIM_OK;
}

uim_status_t uim_task_cancel(uim_task_manager_t *m, uim_core_runtime_t *runtime,
    const uim_task_id_v1_t *id) {
  task_slot_t *s;
  if (m == NULL || runtime == NULL || id == NULL) return UIM_ERR_INVALID_ARGUMENT;
  s = find(m, id, NULL);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  /* The current remote operation is read-only/idempotent but has no protocol
     cancellation handshake. Do not pretend local cancellation stopped it. */
  if (s->has_remote != 0U && s->remote_response_ready == 0U)
    return UIM_ERR_BUSY;
  if (s->has_operation == 0U) {
    if (s->state != UIM_CORE_TASK_STATE_QUEUED)
      return UIM_ERR_INVALID_STATE;
    if (s->state_version == UINT64_MAX)
      return UIM_CORE_RUNTIME_ERR_EXHAUSTED;
    if (s->timer_active != 0U) {
      uim_timer_status_t ts = uim_timer_cancel(m->timers, s->timer);
      if (ts == UIM_TIMER_TOO_LATE) return UIM_ERR_BUSY;
      if (ts != UIM_TIMER_OK) return map_timer_status(ts);
      s->timer_active = 0U;
    }
    (void)set_state(s, UIM_CORE_TASK_STATE_CANCELLED);
    s->terminal_state = UIM_CORE_TASK_STATE_CANCELLED;
    return UIM_OK;
  }
  return uim_core_runtime_operation_cancel(runtime, &s->operation_id);
}

uim_status_t uim_task_result_operation(const uim_task_manager_t *m,
    const uim_task_id_v1_t *id, uim_operation_id_v1_t *out) {
  task_slot_t *s;
  if (m == NULL || id == NULL || out == NULL) return UIM_ERR_INVALID_ARGUMENT;
  s = find((uim_task_manager_t *)(void *)m, id, NULL);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (s->has_remote != 0U || s->has_operation == 0U ||
      s->completion_consumed != 0U)
    return UIM_CORE_RUNTIME_ERR_EMPTY;
  *out = s->operation_id;
  return UIM_OK;
}

uim_status_t uim_task_remote_result_consume(uim_task_manager_t *m,
    const uim_task_id_v1_t *id, void *result, size_t capacity, size_t *required) {
  task_slot_t *s;
  if (m == NULL || id == NULL || required == NULL ||
      (result == NULL && capacity != 0U)) return UIM_ERR_INVALID_ARGUMENT;
  s = find(m, id, NULL);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (s->has_remote == 0U) return UIM_CORE_RUNTIME_ERR_EMPTY;
  if (s->state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN ||
      s->terminal_state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN)
    return UIM_ERR_BUSY;
  if (s->remote_response_ready == 0U || s->remote_result_consumed != 0U)
    return UIM_CORE_RUNTIME_ERR_EMPTY;
  *required = s->remote_result_size;
  if (capacity < s->remote_result_size) return UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL;
  if (s->remote_result_size != 0U)
    memcpy(result, s->remote_result, s->remote_result_size);
  s->remote_result_consumed = 1U;
  s->completion_consumed = 1U;
  return UIM_OK;
}

int uim_task_remote_response_consumed(uim_task_manager_t *m,
    const uim_core_remote_capability_response_v1_t *response) {
  size_t i;
  if (m == NULL || response == NULL ||
      response->response_kind != UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1)
    return 0;
  for (i = 0U; i < m->capacity; ++i) {
    task_slot_t *s = slot_at(m, i);
    uint32_t state;
    if (s->active == 0U || s->has_remote == 0U ||
        s->remote_request_id != response->request_id ||
        s->remote_session_generation != response->source_session_generation ||
        memcmp(s->remote_device_id, response->source_device_id,
               UIM_CORE_IDENTITY_DEVICE_ID_BYTES) != 0 ||
        s->remote_response_ready != 0U) continue;
    if (response->status == UIM_CORE_REMOTE_CAPABILITY_STATUS_UNKNOWN ||
        response->status == UIM_CORE_REMOTE_CAPABILITY_STATUS_TIMEOUT) {
      state = UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
    } else if (response->status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK) {
      state = UIM_CORE_TASK_STATE_SUCCEEDED;
    } else {
      state = UIM_CORE_TASK_STATE_FAILED;
    }
    s->terminal_state = state;
    if (state != UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN) {
      s->remote_response_ready = 1U;
      s->remote_result_size = response->result_size;
      if (response->result_size <= sizeof(s->remote_result) &&
          response->result_size != 0U)
        memcpy(s->remote_result, response->result, response->result_size);
      else if (response->result_size > sizeof(s->remote_result)) {
        s->terminal_state = UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
        state = UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
      }
    }
    if (s->state_version != UINT64_MAX) {
      s->state = state;
      ++s->state_version;
    } else {
      /* Preserve the prior state and the unconsumed slot rather than wrap. */
      s->state = UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
      s->terminal_state = UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
      s->remote_response_ready = 0U;
    }
    return 1;
  }
  return 0;
}

void uim_task_timers_cancelled(uim_task_manager_t *m) {
  size_t i;
  if (m == NULL) return;
  for (i = 0U; i < m->capacity; ++i) {
    task_slot_t *s = slot_at(m, i);
    if (s->active != 0U) s->timer_active = 0U;
  }
}

void uim_task_completion_consumed(uim_task_manager_t *m,
    const uim_operation_id_v1_t *id, uint32_t terminal_state) {
  size_t i;
  if (m == NULL || id == NULL) return;
  for (i = 0U; i < m->capacity; ++i) {
    task_slot_t *s = slot_at(m, i);
    if (s->active != 0U && s->has_operation != 0U &&
        s->operation_id.opaque[0] == id->opaque[0] &&
        s->operation_id.opaque[1] == id->opaque[1]) {
      s->terminal_state = terminal_state == UIM_OPERATION_STATE_SUCCEEDED
          ? UIM_CORE_TASK_STATE_SUCCEEDED
          : terminal_state == UIM_OPERATION_STATE_FAILED
              ? UIM_CORE_TASK_STATE_FAILED
              : s->timed_out != 0U &&
                terminal_state == UIM_OPERATION_STATE_CANCELLED
                  ? UIM_CORE_TASK_STATE_EXPIRED
                  : UIM_CORE_TASK_STATE_CANCELLED;
      s->completion_consumed = 1U;
      return;
    }
  }
}

uim_status_t uim_task_release(uim_task_manager_t *m, const uim_task_id_v1_t *id) {
  task_slot_t *s;
  if (m == NULL || id == NULL) return UIM_ERR_INVALID_ARGUMENT;
  s = find(m, id, NULL);
  if (s == NULL) return UIM_CORE_TASK_ERR_NOT_FOUND;
  if (s->has_remote != 0U &&
      (s->state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN ||
       s->terminal_state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN ||
       s->remote_response_ready == 0U || s->remote_result_consumed == 0U))
    return UIM_ERR_BUSY;
  if (s->has_operation != 0U && s->completion_consumed == 0U)
    return UIM_ERR_BUSY;
  if (s->timer_active != 0U) {
    uim_timer_status_t ts = uim_timer_cancel(m->timers, s->timer);
    if (ts != UIM_TIMER_OK && ts != UIM_TIMER_TOO_LATE)
      return map_timer_status(ts);
    s->timer_active = 0U;
  }
  memset(s, 0, m->slot_stride);
  --m->live;
  return UIM_OK;
}

int uim_task_event_is_internal(const uim_task_manager_t *m,
                               const uim_event_view_t *view) {
  return m != NULL && view != NULL && view->type == TASK_TIMER_EVENT_TYPE;
}

int uim_task_capture_events(uim_task_manager_t *m, size_t *out_count) {
  size_t captured = 0U;
  unsigned char payload[UIM_TIMER_EVENT_ENVELOPE_SIZE + TASK_TIMER_PAYLOAD_SIZE];
  if (m == NULL || out_count == NULL) return 0;
  for (;;) {
    uim_event_view_t view;
    size_t required = 0U;
    uim_event_queue_status_t qs = uim_event_queue_peek(
        m->events, &view, payload, sizeof(payload), &required);
    if (qs == UIM_EVENT_QUEUE_EMPTY ||
        (qs == UIM_EVENT_QUEUE_OK && view.type != TASK_TIMER_EVENT_TYPE))
      break;
    if (qs != UIM_EVENT_QUEUE_OK || required != sizeof(payload) ||
        read_le(payload + 28U, 8U) != TASK_TIMER_PAYLOAD_SIZE)
      return 0;
    qs = uim_event_queue_pop(m->events, &view, payload, sizeof(payload),
                             &required);
    if (qs != UIM_EVENT_QUEUE_OK) return 0;
    {
      uim_task_id_v1_t id;
      task_slot_t *s;
      uim_timer_handle_t event_timer;
      uim_operation_handle_t operation;
      uim_operation_state_t op_state;
      uim_operation_status_t os;
      memcpy(&id, payload + UIM_TIMER_EVENT_ENVELOPE_SIZE, sizeof(id));
      event_timer.instance_domain = read_le(payload, 8U);
      event_timer.slot = (uint32_t)read_le(payload + 8U, 4U);
      event_timer.generation = read_le(payload + 12U, 8U);
      s = find(m, &id, NULL);
      if (s != NULL && s->timer_active != 0U &&
          same_timer(s->timer, event_timer)) {
        s->timer_active = 0U;
        if (s->has_remote != 0U) {
          /* A local deadline cannot prove whether the remote operation ran. */
          if (set_state(s, UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN) != UIM_OK)
            return 0;
          s->terminal_state = UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN;
          s->timed_out = 1U;
        } else if (s->has_operation == 0U) {
          if (s->state == UIM_CORE_TASK_STATE_QUEUED &&
              set_state(s, UIM_CORE_TASK_STATE_EXPIRED) != UIM_OK)
            return 0;
        } else if (uim_operation_handle_from_public_id(m->operations,
                       s->operation_id.opaque[0], s->operation_id.opaque[1],
                       &operation)) {
          os = uim_operation_status(m->operations, operation, &op_state);
          if (os != UIM_OPERATION_OK) return 0;
          if (op_state == UIM_OPERATION_ACCEPTED) {
            if (s->state_version == UINT64_MAX) return 0;
            os = uim_operation_cancel_request(m->operations, operation);
            if (os != UIM_OPERATION_OK) return 0;
            s->timed_out = 1U;
            if (set_state(s, UIM_CORE_TASK_STATE_EXPIRED) != UIM_OK)
              return 0;
          } else if (op_state == UIM_OPERATION_RUNNING ||
                     op_state == UIM_OPERATION_CANCEL_REQUESTED) {
            os = uim_operation_mark_unknown(m->operations, operation,
                                             UIM_OPERATION_UNKNOWN_REASON_HOST);
            if (os != UIM_OPERATION_OK) return 0;
          } else if (op_state == UIM_OPERATION_OUTCOME_UNKNOWN) {
            /* Preserve UNKNOWN and its operation resources. */
          }
        } else if (s->completion_consumed == 0U) {
          return 0;
        }
      }
    }
    ++captured;
  }
  *out_count = captured;
  return 1;
}
