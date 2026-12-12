#include "timer_internal.h"
#include "event_queue_internal.h"
#include "device_internal.h"
#include "memory_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { \
  fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; \
} } while (0)

typedef struct allocation_record {
  void *returned, *raw;
  size_t size, alignment;
} allocation_record_t;
typedef struct allocator_state {
  size_t calls, allocations, frees, fail_on, misalign_on, count;
  allocation_record_t records[32];
  int error;
} allocator_state_t;
typedef struct fixture {
  uim_core_t *core;
  uim_handle_registry_t *handles;
  uim_event_queue_t *events;
  uim_timer_manager_t *timers;
  allocator_state_t allocator_state;
} fixture_t;

static void *test_allocate(void *ctx, size_t size, size_t alignment) {
  allocator_state_t *s = (allocator_state_t *)ctx;
  void *raw, *aligned, *returned;
  uintptr_t address;
  size_t rem, i;
  ++s->calls;
  if (s->fail_on != 0U && s->calls == s->fail_on) return NULL;
  if (s->count >= 32U || size > SIZE_MAX - alignment - 1U) {
    s->error = 1; return NULL;
  }
  raw = malloc(size + alignment + 1U);
  if (raw == NULL) return NULL;
  address = (uintptr_t)raw; rem = (size_t)(address % alignment);
  aligned = rem == 0U ? raw : (unsigned char *)raw + alignment - rem;
  returned = s->misalign_on == s->calls ?
      (unsigned char *)aligned + 1U : aligned;
  i = s->count++;
  ++s->allocations;
  s->records[i].returned = returned; s->records[i].raw = raw;
  s->records[i].size = size; s->records[i].alignment = alignment;
  return returned;
}
static void test_deallocate(void *ctx, void *ptr, size_t size,
                            size_t alignment) {
  allocator_state_t *s = (allocator_state_t *)ctx;
  size_t i;
  for (i = 0U; i < s->count; ++i) if (s->records[i].returned == ptr) {
    if (s->records[i].size != size || s->records[i].alignment != alignment)
      s->error = 1;
    free(s->records[i].raw);
    s->records[i] = s->records[s->count - 1U]; --s->count; ++s->frees;
    return;
  }
  s->error = 1;
}

static int open_components(fixture_t *f, size_t qcap, size_t capacity,
                           size_t payload, uint64_t budget) {
  uim_core_config_v1_t config;
  uim_allocator_v1_t allocator;
  memset(f, 0, sizeof(*f));
  memset(&config, 0, sizeof(config));
  memset(&allocator, 0, sizeof(allocator));
  config.struct_size = (uint32_t)sizeof(config);
  config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &f->allocator_state;
  allocator.allocate = test_allocate;
  allocator.deallocate = test_deallocate;
  allocator.instance_budget_bytes = budget;
  if (uim_core_create(&config, &allocator, &f->core) != UIM_OK) return 0;
  if (uim_handle_registry_open(f->core, capacity + 2U, &f->handles) != UIM_HANDLE_OK) return 0;
  if (uim_event_queue_open(f->core, qcap, 36U + payload, &f->events) != UIM_EVENT_QUEUE_OK) return 0;
  return 1;
}
static int open_fixture(fixture_t *f, size_t qcap, size_t capacity,
                        size_t payload) {
  if (!open_components(f, qcap, capacity, payload, UINT64_C(1048576))) return 0;
  if (uim_timer_manager_open(f->core, f->handles, f->events, capacity,
                             payload, &f->timers) != UIM_TIMER_OK) return 0;
  return 1;
}
static int close_fixture(fixture_t *f) {
  if (f->timers != NULL && uim_timer_manager_close(&f->timers) != UIM_TIMER_OK) return 0;
  if (f->events != NULL && uim_event_queue_close(&f->events) != UIM_EVENT_QUEUE_OK) return 0;
  if (f->handles != NULL && uim_handle_registry_close(&f->handles) != UIM_HANDLE_OK) return 0;
  if (uim_core_destroy(&f->core) != UIM_OK) return 0;
  return f->allocator_state.count == 0U &&
         f->allocator_state.allocations == f->allocator_state.frees &&
         f->allocator_state.error == 0;
}
static int collect(fixture_t *f, uint64_t now, size_t limit, size_t *n,
                   int *immediate, int *valid, uint64_t *wake) {
  return uim_timer_collect_due(f->timers, now, limit, n, immediate, valid, wake)
      == UIM_TIMER_OK;
}
static int pop(fixture_t *f, uint32_t type, const unsigned char *bytes,
               size_t size) {
  uim_event_view_t view;
  unsigned char actual[128];
  size_t required = 0U;
  if (size > sizeof(actual)) return 0;
  if (uim_event_queue_pop(f->events, &view, actual, sizeof(actual), &required)
      != UIM_EVENT_QUEUE_OK) return 0;
  return view.type == type && required == size &&
         view.payload_size == size && memcmp(actual, bytes, size) == 0;
}
static void le(unsigned char *dst, uint64_t n, size_t count) {
  size_t i;
  for (i = 0U; i < count; ++i) dst[i] = (unsigned char)(n >> (8U * i));
}
static void expected(unsigned char *out, uim_timer_handle_t h, uint64_t ordinal,
                     const unsigned char *payload, size_t n) {
  le(out, h.instance_domain, 8U); le(out + 8U, h.slot, 4U);
  le(out + 12U, h.generation, 8U); le(out + 20U, ordinal, 8U);
  le(out + 28U, n, 8U); if (n != 0U) memcpy(out + 36U, payload, n);
}

static int one_shot_and_periodic(void) {
  fixture_t f;
  uim_timer_handle_t once, periodic;
  unsigned char source[2] = {0xA1U, 0xB2U}, bytes[38];
  size_t n = 99U;
  int immediate = 9, valid = 9;
  uint64_t wake = 99U;
  CHECK(open_fixture(&f, 8U, 4U, 2U));
  CHECK(uim_timer_schedule(f.timers, 10U, 10U, 0U, 7U, source, 2U, &once) == UIM_TIMER_OK);
  source[0] = 0U;
  CHECK(uim_timer_manager_close(&f.timers) == UIM_TIMER_BUSY);
  CHECK(collect(&f, 10U, 0U, &n, &immediate, &valid, &wake));
  CHECK(n == 0U && immediate == 1 && valid == 1 && wake == 10U);
  CHECK(collect(&f, 10U, 1U, &n, &immediate, &valid, &wake));
  CHECK(n == 1U && immediate == 0 && valid == 0);
  expected(bytes, once, 1U, (const unsigned char *)"\xA1\xB2", 2U);
  CHECK(pop(&f, 7U, bytes, sizeof(bytes)));
  CHECK(uim_timer_cancel(f.timers, once) == UIM_TIMER_TOO_LATE);

  CHECK(uim_timer_schedule(f.timers, 10U, 12U, 3U, 9U, NULL, 0U, &periodic) == UIM_TIMER_OK);
  CHECK(collect(&f, 21U, 2U, &n, &immediate, &valid, &wake));
  CHECK(n == 2U && immediate == 1 && valid == 1 && wake == 21U);
  expected(bytes, periodic, 1U, NULL, 0U); CHECK(pop(&f, 9U, bytes, 36U));
  expected(bytes, periodic, 2U, NULL, 0U); CHECK(pop(&f, 9U, bytes, 36U));
  CHECK(collect(&f, 21U, 2U, &n, &immediate, &valid, &wake));
  CHECK(n == 2U && immediate == 0 && valid == 1 && wake == 24U);
  expected(bytes, periodic, 3U, NULL, 0U); CHECK(pop(&f, 9U, bytes, 36U));
  expected(bytes, periodic, 4U, NULL, 0U); CHECK(pop(&f, 9U, bytes, 36U));
  CHECK(uim_timer_cancel(f.timers, periodic) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));
  return 0;
}

static int queue_full_order_and_clock(void) {
  fixture_t f;
  uim_timer_handle_t a, b, unchanged;
  unsigned char seed = 3U, bytes[37];
  size_t n = 71U;
  int immediate = 7, valid = 8;
  uint64_t wake = 99U;
  uim_event_view_t view;
  size_t required;
  CHECK(open_fixture(&f, 1U, 4U, 1U));
  CHECK(uim_timer_schedule(f.timers, 100U, 101U, 0U, 1U, &seed, 1U, &a) == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 100U, 101U, 0U, 2U, &seed, 1U, &b) == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 99U, 101U, 0U, 3U, &seed, 1U, &a) == UIM_TIMER_CLOCK_REGRESSION);
  CHECK(uim_timer_schedule(f.timers, 100U, 99U, 0U, 3U, &seed, 1U, &a) == UIM_TIMER_INVALID);
  CHECK(uim_event_queue_push(f.events, 55U, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_timer_collect_due(f.timers, 101U, 2U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_QUEUE_FULL);
  CHECK(n == 0U && immediate == 1 && valid == 1 && wake == 101U);
  CHECK(uim_event_queue_pop(f.events, &view, NULL, 0U, &required) == UIM_EVENT_QUEUE_OK);
  CHECK(view.type == 55U);
  CHECK(uim_timer_collect_due(f.timers, 101U, 2U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_QUEUE_FULL);
  CHECK(n == 1U && immediate == 1 && valid == 1 && wake == 101U);
  expected(bytes, a, 1U, &seed, 1U); CHECK(pop(&f, 1U, bytes, 37U));
  unchanged = a;
  CHECK(uim_timer_schedule(f.timers, 100U, 102U, 0U, 3U, &seed, 1U,
                           &unchanged) == UIM_TIMER_CLOCK_REGRESSION);
  CHECK(unchanged.instance_domain == a.instance_domain &&
        unchanged.slot == a.slot && unchanged.generation == a.generation);
  CHECK(uim_timer_collect_due(f.timers, 101U, 1U, &n, &immediate, &valid, &wake) == UIM_TIMER_OK);
  CHECK(n == 1U && !immediate && !valid);
  expected(bytes, b, 1U, &seed, 1U); CHECK(pop(&f, 2U, bytes, 37U));
  CHECK(uim_timer_cancel(f.timers, b) == UIM_TIMER_TOO_LATE);
  CHECK(close_fixture(&f));
  return 0;
}

static int exhaustion_and_cancel(void) {
  fixture_t f;
  uim_timer_handle_t h, h2;
  unsigned char bytes[36];
  size_t n = 0U;
  int immediate = 0, valid = 0;
  uint64_t wake = 0U;
  CHECK(open_fixture(&f, 4U, 3U, 0U));
  CHECK(uim_timer_schedule(f.timers, 0U, 1U, 1U, 4U, NULL, 0U, &h) == UIM_TIMER_OK);
  CHECK(uim_timer_test_expiration_ordinal(f.timers, h, UINT64_MAX));
  CHECK(collect(&f, 1U, 1U, &n, &immediate, &valid, &wake));
  CHECK(n == 1U && !valid);
  expected(bytes, h, UINT64_MAX, NULL, 0U); CHECK(pop(&f, 4U, bytes, 36U));
  CHECK(uim_timer_cancel(f.timers, h) == UIM_TIMER_TOO_LATE);
  CHECK(uim_timer_schedule(f.timers, 1U, 2U, 0U, 5U, NULL, 0U, &h) == UIM_TIMER_OK);
  CHECK(uim_timer_cancel(f.timers, h) == UIM_TIMER_OK);
  CHECK(uim_timer_cancel(f.timers, h) == UIM_TIMER_TOO_LATE);
  CHECK(uim_timer_test_schedule_sequence(f.timers, UINT64_MAX));
  CHECK(uim_timer_schedule(f.timers, 2U, 2U, 0U, 3U, NULL, 0U, &h) == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 2U, 2U, 0U, 3U, NULL, 0U, &h2) == UIM_TIMER_EXHAUSTED);
  CHECK(collect(&f, 2U, 1U, &n, &immediate, &valid, &wake));
  CHECK(n == 1U && !valid);
  expected(bytes, h, 1U, NULL, 0U); CHECK(pop(&f, 3U, bytes, 36U));
  CHECK(close_fixture(&f));
  return 0;
}

static int queue_sequence_poison(void) {
  fixture_t f;
  uim_timer_handle_t h;
  size_t n = 0U;
  int immediate = 0, valid = 0;
  uint64_t wake = 0U;
  uim_event_view_t view;
  unsigned char bytes[36];
  size_t required = 0U;
  CHECK(open_fixture(&f, 4U, 2U, 0U));
  CHECK(uim_event_queue_test_sequence(f.events, UINT64_MAX));
  CHECK(uim_timer_schedule(f.timers, 10U, 10U, 1U, 8U, NULL, 0U, &h) == UIM_TIMER_OK);
  CHECK(uim_timer_collect_due(f.timers, 11U, 2U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_QUEUE_EXHAUSTED);
  CHECK(n == 1U && !immediate && !valid);
  CHECK(uim_event_queue_pop(f.events, &view, bytes, sizeof(bytes), &required) == UIM_EVENT_QUEUE_OK);
  CHECK(view.sequence == UINT64_MAX);
  n = 7U; immediate = 7; valid = 7; wake = 7U;
  CHECK(uim_timer_collect_due(f.timers, 11U, 1U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_QUEUE_EXHAUSTED);
  CHECK(n == 7U && immediate == 7 && valid == 7 && wake == 7U);
  CHECK(uim_timer_cancel(f.timers, h) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));
  return 0;
}

static int capacity_overflow_and_cross_registry(void) {
  fixture_t a, b, exact_deadline;
  uim_timer_handle_t handles[2], unchanged;
  uim_handle_t foreign_handle;
  int foreign_object = 42;
  size_t n = 0U;
  int immediate = 0, valid = 0;
  uint64_t wake = 0U;
  unsigned char bytes[36];
  CHECK(open_fixture(&a, 4U, 2U, 0U));
  CHECK(open_fixture(&b, 4U, 1U, 0U));
  CHECK(uim_timer_schedule(a.timers, 0U, UINT64_MAX, 1U, 6U, NULL, 0U,
                           &handles[0]) == UIM_TIMER_OK);
  CHECK(uim_handle_bind(a.handles, &foreign_object, &foreign_handle) == UIM_HANDLE_OK);
  CHECK(uim_timer_schedule(a.timers, 0U, UINT64_MAX, 0U, 6U, NULL, 0U,
                           &handles[1]) == UIM_TIMER_OK);
  unchanged = handles[1];
  CHECK(uim_timer_schedule(a.timers, 0U, 0U, 0U, 6U, NULL, 0U,
                           &unchanged) == UIM_TIMER_FULL);
  CHECK(unchanged.instance_domain == handles[1].instance_domain &&
        unchanged.slot == handles[1].slot && unchanged.generation == handles[1].generation);
  CHECK(uim_timer_cancel(b.timers, handles[1]) == UIM_TIMER_TOO_LATE);
  CHECK(uim_timer_cancel(a.timers, foreign_handle) == UIM_TIMER_INVALID_HANDLE);
  { void *released = NULL;
    CHECK(uim_handle_release(a.handles, foreign_handle, &released) == UIM_HANDLE_OK);
    CHECK(released == &foreign_object); }
  CHECK(collect(&a, UINT64_MAX, 1U, &n, &immediate, &valid, &wake));
  CHECK(n == 1U && immediate == 1 && valid == 1 && wake == UINT64_MAX);
  expected(bytes, handles[0], 1U, NULL, 0U); CHECK(pop(&a, 6U, bytes, 36U));
  CHECK(collect(&a, UINT64_MAX, 1U, &n, &immediate, &valid, &wake));
  CHECK(n == 1U && !valid);
  expected(bytes, handles[1], 1U, NULL, 0U); CHECK(pop(&a, 6U, bytes, 36U));
  CHECK(close_fixture(&b)); CHECK(close_fixture(&a));

  CHECK(open_fixture(&exact_deadline, 2U, 1U, 0U));
  CHECK(uim_timer_schedule(exact_deadline.timers, 0U, UINT64_MAX - 1U, 1U,
      7U, NULL, 0U, &handles[0]) == UIM_TIMER_OK);
  CHECK(collect(&exact_deadline, UINT64_MAX - 1U, 1U, &n, &immediate,
                &valid, &wake));
  CHECK(n == 1U && valid == 1 && !immediate && wake == UINT64_MAX);
  expected(bytes, handles[0], 1U, NULL, 0U);
  CHECK(pop(&exact_deadline, 7U, bytes, 36U));
  CHECK(collect(&exact_deadline, UINT64_MAX, 1U, &n, &immediate,
                &valid, &wake));
  CHECK(n == 1U && !valid);
  expected(bytes, handles[0], 2U, NULL, 0U);
  CHECK(pop(&exact_deadline, 7U, bytes, 36U));
  CHECK(uim_timer_cancel(exact_deadline.timers, handles[0]) == UIM_TIMER_TOO_LATE);
  CHECK(close_fixture(&exact_deadline));
  return 0;
}

static int invalid_outputs_and_config_poison(void) {
  fixture_t f;
  uim_timer_handle_t handle, sentinel;
  size_t n = 77U;
  int immediate = 78, valid = 79;
  uint64_t wake = 80U;
  CHECK(open_fixture(&f, 4U, 2U, 1U));
  memset(&sentinel, 0x5A, sizeof(sentinel));
  handle = sentinel;
  CHECK(uim_timer_schedule(f.timers, 10U, 9U, 0U, 1U, NULL, 0U, &handle)
        == UIM_TIMER_INVALID);
  CHECK(memcmp(&handle, &sentinel, sizeof(handle)) == 0);
  CHECK(uim_timer_schedule(f.timers, 10U, 10U, 0U, 1U, NULL, 0U, &handle)
        == UIM_TIMER_OK);
  CHECK(uim_timer_collect_due(f.timers, 9U, 1U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_CLOCK_REGRESSION);
  CHECK(n == 77U && immediate == 78 && valid == 79 && wake == 80U);
  CHECK(uim_timer_cancel(f.timers, handle) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));

  /* The manager's declared envelope exceeds this queue's actual payload cap. */
  memset(&f, 0, sizeof(f));
  {
    uim_core_config_v1_t config = {0};
    uim_allocator_v1_t allocator = {0};
    config.struct_size = (uint32_t)sizeof(config);
    config.abi_version = UIM_ABI_VERSION_1;
    allocator.struct_size = (uint32_t)sizeof(allocator);
    allocator.abi_version = UIM_ABI_VERSION_1;
    allocator.context = &f.allocator_state;
    allocator.allocate = test_allocate; allocator.deallocate = test_deallocate;
    allocator.instance_budget_bytes = UINT64_C(1048576);
    CHECK(uim_core_create(&config, &allocator, &f.core) == UIM_OK);
  }
  CHECK(uim_handle_registry_open(f.core, 4U, &f.handles) == UIM_HANDLE_OK);
  CHECK(uim_event_queue_open(f.core, 2U, 36U, &f.events) == UIM_EVENT_QUEUE_OK);
  { uim_timer_manager_t *bad = (uim_timer_manager_t *)(uintptr_t)1U;
    CHECK(uim_timer_manager_open(f.core, f.handles, f.events, SIZE_MAX, 0U,
                                 &bad) == UIM_TIMER_OVERFLOW);
    CHECK(bad == NULL); }
  CHECK(uim_timer_manager_open(f.core, f.handles, f.events, 2U, 1U,
                               &f.timers) == UIM_TIMER_OK);
  CHECK(uim_timer_schedule(f.timers, 0U, 0U, 0U, 2U, "x", 1U, &handle)
        == UIM_TIMER_OK);
  n = 7U; immediate = 7; valid = 7; wake = 7U;
  CHECK(uim_timer_collect_due(f.timers, 0U, 1U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_CONFIG_MISMATCH);
  CHECK(n == 0U && !immediate && !valid && wake == 0U);
  n = 7U; immediate = 7; valid = 7; wake = 7U;
  CHECK(uim_timer_collect_due(f.timers, 0U, 1U, &n, &immediate, &valid, &wake)
        == UIM_TIMER_CONFIG_MISMATCH);
  CHECK(n == 7U && immediate == 7 && valid == 7 && wake == 7U);
  CHECK(uim_timer_cancel(f.timers, handle) == UIM_TIMER_OK);
  CHECK(close_fixture(&f));
  return 0;
}

static int owner_budget_boundary(void) {
  fixture_t probe, exact, short_budget;
  uim_memory_stats_t before, after;
  uint64_t base, manager_cost, exact_budget;
  CHECK(open_components(&probe, 2U, 2U, 0U, UINT64_C(1048576)));
  CHECK(uim_core_memory_stats(probe.core, &before) == UIM_OK);
  CHECK(uim_timer_manager_open(probe.core, probe.handles, probe.events, 2U,
                               0U, &probe.timers) == UIM_TIMER_OK);
  CHECK(uim_core_memory_stats(probe.core, &after) == UIM_OK);
  base = before.committed_bytes;
  manager_cost = after.committed_bytes - before.committed_bytes;
  CHECK(manager_cost > 1U && base <= UINT64_MAX - manager_cost);
  exact_budget = base + manager_cost;
  CHECK(close_fixture(&probe));

  CHECK(open_components(&exact, 2U, 2U, 0U, exact_budget));
  CHECK(uim_timer_manager_open(exact.core, exact.handles, exact.events, 2U,
                               0U, &exact.timers) == UIM_TIMER_OK);
  CHECK(close_fixture(&exact));

  CHECK(open_components(&short_budget, 2U, 2U, 0U, exact_budget - 1U));
  CHECK(uim_timer_manager_open(short_budget.core, short_budget.handles,
      short_budget.events, 2U, 0U, &short_budget.timers)
      == UIM_TIMER_BUDGET_EXCEEDED);
  CHECK(short_budget.timers == NULL);
  CHECK(close_fixture(&short_budget));
  return 0;
}

static int allocator_failure_and_pairing(void) {
  fixture_t f;
  uim_timer_manager_t *out = (uim_timer_manager_t *)(uintptr_t)1U;
  uim_timer_status_t status;
  CHECK(open_components(&f, 2U, 2U, 0U, UINT64_C(1048576)));
  f.allocator_state.fail_on = f.allocator_state.calls + 1U;
  status = uim_timer_manager_open(f.core, f.handles, f.events, 2U, 0U, &out);
  CHECK(status == UIM_TIMER_NO_MEMORY && out == NULL);
  f.allocator_state.fail_on = 0U;
  f.allocator_state.misalign_on = f.allocator_state.calls + 1U;
  out = (uim_timer_manager_t *)(uintptr_t)1U;
  status = uim_timer_manager_open(f.core, f.handles, f.events, 2U, 0U, &out);
  CHECK(status != UIM_TIMER_OK && out == NULL);
  f.allocator_state.misalign_on = 0U;
  CHECK(close_fixture(&f));
  return 0;
}

int main(void) {
  CHECK(one_shot_and_periodic() == 0);
  CHECK(queue_full_order_and_clock() == 0);
  CHECK(exhaustion_and_cancel() == 0);
  CHECK(queue_sequence_poison() == 0);
  CHECK(capacity_overflow_and_cross_registry() == 0);
  CHECK(invalid_outputs_and_config_poison() == 0);
  CHECK(owner_budget_boundary() == 0);
  CHECK(allocator_failure_and_pairing() == 0);
  return 0;
}
