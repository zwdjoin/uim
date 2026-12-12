#include "operation_internal.h"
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
  void *ptr, *raw;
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
  uim_operation_manager_t *manager;
  allocator_state_t allocator;
} fixture_t;

static void *allocate(void *ctx, size_t n, size_t align) {
  allocator_state_t *a = (allocator_state_t *)ctx;
  void *raw, *ptr;
  uintptr_t address;
  size_t rem, i;
  if (a == NULL) return malloc(n);
  ++a->calls;
  if (a->fail_on != 0U && a->calls == a->fail_on) return NULL;
  if (a->count >= 32U || n > SIZE_MAX - align - 1U) { a->error = 1; return NULL; }
  raw = malloc(n + align + 1U);
  if (raw == NULL) return NULL;
  address = (uintptr_t)raw; rem = (size_t)(address % align);
  ptr = rem == 0U ? raw : (unsigned char *)raw + align - rem;
  if (a->misalign_on == a->calls) ptr = (unsigned char *)ptr + 1U;
  i = a->count++;
  a->records[i].ptr = ptr; a->records[i].raw = raw;
  a->records[i].size = n; a->records[i].alignment = align;
  ++a->allocations;
  return ptr;
}
static void deallocate(void *ctx, void *p, size_t n, size_t align) {
  allocator_state_t *a = (allocator_state_t *)ctx;
  size_t i;
  if (a == NULL) { free(p); return; }
  for (i = 0U; i < a->count; ++i) if (a->records[i].ptr == p) {
    if (a->records[i].size != n || a->records[i].alignment != align) a->error = 1;
    free(a->records[i].raw);
    a->records[i] = a->records[a->count - 1U]; --a->count; ++a->frees;
    return;
  }
  a->error = 1;
}
static int open_fixture(fixture_t *f, size_t q, size_t c,
                        size_t max_request, size_t max_result) {
  uim_core_config_v1_t config = {0};
  uim_allocator_v1_t allocator = {0};
  memset(f, 0, sizeof(*f));
  config.struct_size = (uint32_t)sizeof(config);
  config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &f->allocator;
  allocator.allocate = allocate;
  allocator.deallocate = deallocate;
  allocator.instance_budget_bytes = UINT64_C(1048576);
  if (uim_core_create(&config, &allocator, &f->core) != UIM_OK) return 0;
  if (uim_handle_registry_open(f->core, q + 4U, &f->handles) != UIM_HANDLE_OK) return 0;
  if (uim_operation_manager_open(f->core, f->handles, q, c, max_request,
                                  max_result, &f->manager) != UIM_OPERATION_OK) return 0;
  return 1;
}
static int close_fixture(fixture_t *f) {
  if (f->manager != NULL && uim_operation_manager_close(&f->manager) != UIM_OPERATION_OK) return 0;
  if (f->handles != NULL && uim_handle_registry_close(&f->handles) != UIM_HANDLE_OK) return 0;
  if (uim_core_destroy(&f->core) != UIM_OK) return 0;
  return f->allocator.count == 0U && f->allocator.allocations == f->allocator.frees &&
         f->allocator.error == 0;
}
static int read_completion(fixture_t *f, uim_operation_handle_t expected_handle,
                           uim_operation_state_t expected_state,
                           uint64_t expected_seq) {
  uim_operation_handle_t handle;
  uim_operation_state_t state;
  uint64_t sequence;
  if (uim_operation_next_completion(f->manager, &handle, &state, &sequence)
      != UIM_OPERATION_OK) return 0;
  return handle.instance_domain == expected_handle.instance_domain &&
      handle.slot == expected_handle.slot && handle.generation == expected_handle.generation &&
      state == expected_state && sequence == expected_seq;
}

static int lifecycle_and_result(void) {
  fixture_t f;
  uim_operation_handle_t h, out, stale;
  uim_operation_state_t state;
  unsigned char request[3] = {1U, 2U, 3U};
  unsigned char result[4] = {9U, 8U, 7U, 6U};
  unsigned char buffer[4] = {0xCCU, 0xCCU, 0xCCU, 0xCCU};
  size_t required = 88U;
  uint32_t code = 99U;
  uim_operation_handle_t empty_handle;
  uim_operation_state_t empty_state = UIM_OPERATION_RUNNING;
  uint64_t empty_sequence = 92U;
  CHECK(open_fixture(&f, 2U, 2U, 3U, 4U));
  memset(&out, 0x55, sizeof(out));
  CHECK(uim_operation_submit(f.manager, 11U, request, sizeof(request), &h) == UIM_OPERATION_OK);
  request[0] = 99U;
  CHECK(uim_operation_status(f.manager, h, &state) == UIM_OPERATION_OK &&
        state == UIM_OPERATION_ACCEPTED);
  CHECK(uim_operation_manager_close(&f.manager) == UIM_OPERATION_BUSY);
  CHECK(uim_operation_release(f.manager, h) == UIM_OPERATION_BUSY);
  CHECK(uim_operation_read_result(f.manager, h, buffer, sizeof(buffer), &required, &code)
        == UIM_OPERATION_INVALID_STATE);
  CHECK(uim_operation_mark_running(f.manager, h) == UIM_OPERATION_OK);
  CHECK(uim_operation_cancel_request(f.manager, h) == UIM_OPERATION_OK);
  CHECK(uim_operation_status(f.manager, h, &state) == UIM_OPERATION_OK &&
        state == UIM_OPERATION_CANCEL_REQUESTED);
  CHECK(uim_operation_cancel_request(f.manager, h) == UIM_OPERATION_DUPLICATE);
  CHECK(uim_operation_mark_unknown(f.manager, h, 123U) == UIM_OPERATION_OK);
  CHECK(uim_operation_status(f.manager, h, &state) == UIM_OPERATION_OK &&
        state == UIM_OPERATION_OUTCOME_UNKNOWN);
  CHECK(uim_operation_release(f.manager, h) == UIM_OPERATION_BUSY);
  CHECK(uim_operation_mark_unknown(f.manager, h, 124U) == UIM_OPERATION_INVALID_STATE);
  CHECK(uim_operation_complete(f.manager, h, UIM_OPERATION_RESULT_SUCCESS, 42U,
                               result, sizeof(result)) == UIM_OPERATION_OK);
  CHECK(uim_operation_status(f.manager, h, &state) == UIM_OPERATION_OK &&
        state == UIM_OPERATION_COMPLETED);
  CHECK(uim_operation_complete(f.manager, h, UIM_OPERATION_RESULT_FAILURE, 1U,
                               NULL, 0U) == UIM_OPERATION_DUPLICATE);
  CHECK(uim_operation_read_result(f.manager, h, buffer, 2U, &required, &code)
        == UIM_OPERATION_TOO_SMALL);
  CHECK(required == sizeof(result) && code == 42U && buffer[0] == 0xCCU);
  result[0] = 0U;
  CHECK(uim_operation_read_result(f.manager, h, buffer, sizeof(buffer), &required, &code)
        == UIM_OPERATION_OK);
  CHECK(required == 4U && code == 42U && memcmp(buffer, "\x09\x08\x07\x06", 4U) == 0);
  CHECK(read_completion(&f, h, UIM_OPERATION_COMPLETED, 1U));
  CHECK(read_completion(&f, h, UIM_OPERATION_COMPLETED, 1U));
  CHECK(uim_operation_ack_completion(f.manager, h) == UIM_OPERATION_OK);
  CHECK(uim_operation_ack_completion(f.manager, h) == UIM_OPERATION_INVALID_STATE);
  CHECK(uim_operation_release(f.manager, h) == UIM_OPERATION_OK);
  stale = h;
  CHECK(uim_operation_status(f.manager, stale, &state) == UIM_OPERATION_INVALID_HANDLE);
  CHECK(uim_operation_next_completion(f.manager, &empty_handle, &empty_state,
                                       &empty_sequence) == UIM_OPERATION_EMPTY);
  CHECK(empty_handle.instance_domain == 0U && empty_handle.slot == 0U &&
        empty_handle.generation == 0U && empty_state == UIM_OPERATION_ACCEPTED &&
        empty_sequence == 0U);
  CHECK(close_fixture(&f));
  return 0;
}

static int capacity_cancel_and_completion_backpressure(void) {
  fixture_t f;
  uim_operation_handle_t a, b, unchanged;
  uim_operation_state_t state;
  size_t required = 0U;
  uint32_t code = 0U;
  CHECK(open_fixture(&f, 2U, 1U, 1U, 1U));
  CHECK(uim_operation_submit(f.manager, 1U, "A", 1U, &a) == UIM_OPERATION_OK);
  unchanged = a;
  CHECK(uim_operation_submit(f.manager, 2U, "B", 1U, &unchanged)
        == UIM_OPERATION_COMPLETION_FULL);
  CHECK(unchanged.instance_domain == a.instance_domain && unchanged.slot == a.slot &&
        unchanged.generation == a.generation);
  CHECK(uim_operation_submit(f.manager, 3U, "XX", 2U, &unchanged)
        == UIM_OPERATION_TOO_LARGE);
  CHECK(unchanged.instance_domain == a.instance_domain && unchanged.slot == a.slot &&
        unchanged.generation == a.generation);
  CHECK(uim_operation_cancel_request(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_status(f.manager, a, &state) == UIM_OPERATION_OK &&
        state == UIM_OPERATION_CANCELLED);
  CHECK(read_completion(&f, a, UIM_OPERATION_CANCELLED, 1U));
  CHECK(uim_operation_ack_completion(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_submit(f.manager, 2U, "B", 1U, &b) == UIM_OPERATION_OK);
  CHECK(uim_operation_release(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_complete(f.manager, b, UIM_OPERATION_RESULT_FAILURE,
                               13U, "x", 1U) == UIM_OPERATION_OK);
  CHECK(read_completion(&f, b, UIM_OPERATION_FAILED, 2U));
  CHECK(uim_operation_ack_completion(f.manager, b) == UIM_OPERATION_OK);
  CHECK(uim_operation_read_result(f.manager, b, NULL, 0U, &required, &code)
        == UIM_OPERATION_TOO_SMALL);
  CHECK(required == 1U && code == 13U);
  CHECK(uim_operation_release(f.manager, b) == UIM_OPERATION_OK);
  CHECK(close_fixture(&f));
  return 0;
}

static int operation_capacity_and_stopped_cleanup(void) {
  fixture_t f;
  uim_operation_handle_t a, b, unchanged;
  uim_operation_handle_t out_handle;
  uim_operation_state_t out_state = UIM_OPERATION_RUNNING;
  uint64_t out_sequence = UINT64_MAX;
  CHECK(open_fixture(&f, 1U, 2U, 0U, 0U));
  CHECK(uim_operation_submit(f.manager, 1U, NULL, 0U, &a) == UIM_OPERATION_OK);
  unchanged = a;
  CHECK(uim_operation_submit(f.manager, 2U, NULL, 0U, &unchanged) == UIM_OPERATION_FULL);
  CHECK(unchanged.instance_domain == a.instance_domain && unchanged.slot == a.slot &&
        unchanged.generation == a.generation);
  CHECK(uim_operation_cancel_request(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_ack_completion(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_submit(f.manager, 2U, NULL, 0U, &b) == UIM_OPERATION_FULL);
  CHECK(uim_operation_release(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_submit(f.manager, 2U, NULL, 0U, &b) == UIM_OPERATION_OK);
  CHECK(uim_operation_mark_running(f.manager, b) == UIM_OPERATION_OK);
  CHECK(uim_core_init(f.core) == UIM_OK);
  CHECK(uim_core_start(f.core) == UIM_OK);
  CHECK(uim_core_request_stop(f.core) == UIM_OK);
  CHECK(uim_operation_mark_unknown(f.manager, b, 5U) == UIM_OPERATION_OK);
  CHECK(uim_operation_next_completion(f.manager, &out_handle, &out_state,
                                      &out_sequence) == UIM_OPERATION_EMPTY);
  CHECK(out_handle.instance_domain == 0U && out_state == UIM_OPERATION_ACCEPTED &&
        out_sequence == 0U);
  CHECK(uim_operation_manager_close(&f.manager) == UIM_OPERATION_BUSY);
  CHECK(uim_operation_release(f.manager, b) == UIM_OPERATION_BUSY);
  CHECK(uim_core_destroy(&f.core) == UIM_ERR_BUSY);
  CHECK(uim_operation_complete(f.manager, b, UIM_OPERATION_RESULT_SUCCESS,
                               4U, NULL, 0U) == UIM_OPERATION_OK);
  CHECK(uim_operation_ack_completion(f.manager, b) == UIM_OPERATION_OK);
  CHECK(uim_operation_release(f.manager, b) == UIM_OPERATION_OK);
  CHECK(close_fixture(&f));
  return 0;
}

static int sequence_credit_and_foreign_handle(void) {
  fixture_t f, other;
  uim_operation_handle_t a, b, foreign;
  uim_handle_t foreign_token;
  uim_operation_state_t state;
  int object = 0;
  CHECK(open_fixture(&f, 3U, 3U, 0U, 0U));
  CHECK(open_fixture(&other, 1U, 1U, 0U, 0U));
  CHECK(uim_operation_test_sequence(f.manager, UINT64_MAX - 1U));
  CHECK(uim_operation_submit(f.manager, 1U, NULL, 0U, &a) == UIM_OPERATION_OK);
  CHECK(uim_operation_submit(f.manager, 2U, NULL, 0U, &b) == UIM_OPERATION_OK);
  CHECK(uim_operation_submit(f.manager, 3U, NULL, 0U, &foreign) == UIM_OPERATION_EXHAUSTED);
  CHECK(uim_operation_complete(f.manager, b, UIM_OPERATION_RESULT_SUCCESS, 2U,
                               NULL, 0U) == UIM_OPERATION_OK);
  CHECK(read_completion(&f, b, UIM_OPERATION_COMPLETED, UINT64_MAX - 1U));
  CHECK(uim_operation_ack_completion(f.manager, b) == UIM_OPERATION_OK);
  CHECK(uim_operation_complete(f.manager, a, UIM_OPERATION_RESULT_CANCELLED, 1U,
                               NULL, 0U) == UIM_OPERATION_OK);
  CHECK(read_completion(&f, a, UIM_OPERATION_CANCELLED, UINT64_MAX));
  CHECK(uim_operation_ack_completion(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_submit(f.manager, 4U, NULL, 0U, &foreign) == UIM_OPERATION_EXHAUSTED);
  CHECK(uim_operation_release(f.manager, a) == UIM_OPERATION_OK);
  CHECK(uim_operation_release(f.manager, b) == UIM_OPERATION_OK);

  CHECK(uim_handle_bind(f.handles, &object, &foreign_token) == UIM_HANDLE_OK);
  foreign.instance_domain = foreign_token.instance_domain;
  foreign.slot = foreign_token.slot; foreign.generation = foreign_token.generation;
  CHECK(uim_operation_status(f.manager, foreign, &state) == UIM_OPERATION_INVALID_HANDLE);
  { void *released = NULL;
    CHECK(uim_handle_release(f.handles, foreign_token, &released) == UIM_HANDLE_OK);
    CHECK(released == &object); }
  CHECK(uim_operation_status(other.manager, a, &state) == UIM_OPERATION_INVALID_HANDLE);
  CHECK(close_fixture(&other)); CHECK(close_fixture(&f));
  return 0;
}

static int invalid_outputs_and_overflow(void) {
  fixture_t f;
  uim_operation_handle_t h, unchanged;
  size_t required = 77U;
  uint32_t code = 88U;
  uint64_t sequence = 99U;
  uim_operation_state_t notice_state = UIM_OPERATION_RUNNING;
  uim_operation_handle_t notice;
  uim_operation_manager_t *bad = (uim_operation_manager_t *)(uintptr_t)1U;
  CHECK(open_fixture(&f, 2U, 2U, 1U, 1U));
  CHECK(uim_operation_manager_open(f.core, f.handles, 0U, 1U, 0U, 0U,
                                  &bad) == UIM_OPERATION_INVALID_CONFIG);
  CHECK(bad == NULL);
  bad = (uim_operation_manager_t *)(uintptr_t)1U;
  CHECK(uim_operation_manager_open(f.core, f.handles, 1U, 0U, 0U, 0U,
                                  &bad) == UIM_OPERATION_INVALID_CONFIG);
  CHECK(bad == NULL);
  CHECK(uim_operation_manager_open(f.core, f.handles, SIZE_MAX, 1U, 0U, 0U,
                                  &bad) == UIM_OPERATION_OVERFLOW);
  CHECK(bad == NULL);
  memset(&unchanged, 0xA5, sizeof(unchanged)); h = unchanged;
  CHECK(uim_operation_submit(f.manager, 1U, "XX", 2U, &h) == UIM_OPERATION_TOO_LARGE);
  CHECK(memcmp(&h, &unchanged, sizeof(h)) == 0);
  CHECK(uim_operation_submit(f.manager, 1U, NULL, 0U, &h) == UIM_OPERATION_OK);
  CHECK(uim_operation_status(f.manager, h, NULL) == UIM_OPERATION_INVALID);
  CHECK(uim_operation_next_completion(f.manager, &notice, &notice_state, NULL)
        == UIM_OPERATION_INVALID);
  CHECK(uim_operation_read_result(f.manager, h, NULL, 0U, NULL, &code)
        == UIM_OPERATION_INVALID);
  CHECK(required == 77U && code == 88U && sequence == 99U);
  CHECK(uim_operation_manager_close(&f.manager) == UIM_OPERATION_BUSY);
  CHECK(uim_operation_cancel_request(f.manager, h) == UIM_OPERATION_OK);
  CHECK(uim_operation_ack_completion(f.manager, h) == UIM_OPERATION_OK);
  CHECK(uim_operation_release(f.manager, h) == UIM_OPERATION_OK);
  CHECK(close_fixture(&f));
  return 0;
}

static int budget_boundary(void) {
  fixture_t probe, exact, short_budget;
  uim_memory_stats_t before, after;
  uint64_t base, cost, budget;
  CHECK(open_fixture(&probe, 2U, 2U, 2U, 2U));
  CHECK(uim_core_memory_stats(probe.core, &before) == UIM_OK);
  /* The manager was included in open_fixture; isolate its cost with a fresh
     owner whose registry is the only prior pool. */
  CHECK(close_fixture(&probe));

  /* Determine exact pool commitment by measuring registry then manager. */
  {
    uim_core_config_v1_t config = {0};
    uim_allocator_v1_t allocator = {0};
    memset(&probe, 0, sizeof(probe));
    config.struct_size = (uint32_t)sizeof(config);
    config.abi_version = UIM_ABI_VERSION_1;
    allocator.struct_size = (uint32_t)sizeof(allocator);
    allocator.abi_version = UIM_ABI_VERSION_1;
    allocator.allocate = allocate; allocator.deallocate = deallocate;
    allocator.instance_budget_bytes = UINT64_C(1048576);
    CHECK(uim_core_create(&config, &allocator, &probe.core) == UIM_OK);
    CHECK(uim_handle_registry_open(probe.core, 6U, &probe.handles) == UIM_HANDLE_OK);
    CHECK(uim_core_memory_stats(probe.core, &before) == UIM_OK);
    CHECK(uim_operation_manager_open(probe.core, probe.handles, 2U, 2U,
                                    2U, 2U, &probe.manager) == UIM_OPERATION_OK);
    CHECK(uim_core_memory_stats(probe.core, &after) == UIM_OK);
    base = before.committed_bytes; cost = after.committed_bytes - base;
    CHECK(cost > 1U && base <= UINT64_MAX - cost);
    CHECK(uim_operation_manager_close(&probe.manager) == UIM_OPERATION_OK);
    CHECK(uim_handle_registry_close(&probe.handles) == UIM_HANDLE_OK);
    CHECK(uim_core_destroy(&probe.core) == UIM_OK);
  }
  budget = base + cost;
  /* Registry setup is deterministic; use its exact measured committed bytes
     and manager allocation size to prove the one-byte-short case. */
  {
    uim_core_config_v1_t config = {0};
    uim_allocator_v1_t allocator = {0};
    memset(&exact, 0, sizeof(exact));
    config.struct_size = (uint32_t)sizeof(config); config.abi_version = UIM_ABI_VERSION_1;
    allocator.struct_size = (uint32_t)sizeof(allocator); allocator.abi_version = UIM_ABI_VERSION_1;
    allocator.allocate = allocate; allocator.deallocate = deallocate;
    allocator.instance_budget_bytes = budget;
    CHECK(uim_core_create(&config, &allocator, &exact.core) == UIM_OK);
    CHECK(uim_handle_registry_open(exact.core, 6U, &exact.handles) == UIM_HANDLE_OK);
    CHECK(uim_operation_manager_open(exact.core, exact.handles, 2U, 2U,
                                    2U, 2U, &exact.manager) == UIM_OPERATION_OK);
    CHECK(uim_operation_manager_close(&exact.manager) == UIM_OPERATION_OK);
    CHECK(uim_handle_registry_close(&exact.handles) == UIM_HANDLE_OK);
    CHECK(uim_core_destroy(&exact.core) == UIM_OK);
  }
  {
    uim_core_config_v1_t config = {0};
    uim_allocator_v1_t allocator = {0};
    memset(&short_budget, 0, sizeof(short_budget));
    config.struct_size = (uint32_t)sizeof(config); config.abi_version = UIM_ABI_VERSION_1;
    allocator.struct_size = (uint32_t)sizeof(allocator); allocator.abi_version = UIM_ABI_VERSION_1;
    allocator.allocate = allocate; allocator.deallocate = deallocate;
    allocator.instance_budget_bytes = budget - 1U;
    CHECK(uim_core_create(&config, &allocator, &short_budget.core) == UIM_OK);
    CHECK(uim_handle_registry_open(short_budget.core, 6U, &short_budget.handles)
          == UIM_HANDLE_OK);
    CHECK(uim_operation_manager_open(short_budget.core, short_budget.handles,
          2U, 2U, 2U, 2U, &short_budget.manager)
          == UIM_OPERATION_BUDGET_EXCEEDED);
    CHECK(short_budget.manager == NULL);
    CHECK(uim_handle_registry_close(&short_budget.handles) == UIM_HANDLE_OK);
    CHECK(uim_core_destroy(&short_budget.core) == UIM_OK);
  }
  return 0;
}

static int allocation_failure_and_alignment(void) {
  fixture_t f;
  uim_core_config_v1_t config = {0};
  uim_allocator_v1_t allocator = {0};
  uim_operation_manager_t *out = (uim_operation_manager_t *)(uintptr_t)1U;
  uim_operation_status_t status;
  memset(&f, 0, sizeof(f));
  config.struct_size = (uint32_t)sizeof(config); config.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = (uint32_t)sizeof(allocator); allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &f.allocator; allocator.allocate = allocate; allocator.deallocate = deallocate;
  allocator.instance_budget_bytes = UINT64_C(1048576);
  CHECK(uim_core_create(&config, &allocator, &f.core) == UIM_OK);
  CHECK(uim_handle_registry_open(f.core, 6U, &f.handles) == UIM_HANDLE_OK);
  f.allocator.fail_on = f.allocator.calls + 1U;
  status = uim_operation_manager_open(f.core, f.handles, 2U, 2U, 1U, 1U, &out);
  CHECK(status == UIM_OPERATION_NO_MEMORY && out == NULL);
  f.allocator.fail_on = 0U;
  f.allocator.misalign_on = f.allocator.calls + 1U;
  out = (uim_operation_manager_t *)(uintptr_t)1U;
  status = uim_operation_manager_open(f.core, f.handles, 2U, 2U, 1U, 1U, &out);
  CHECK(status != UIM_OPERATION_OK && out == NULL);
  f.allocator.misalign_on = 0U;
  CHECK(uim_operation_manager_open(f.core, f.handles, 2U, 2U, 1U, 1U,
                                  &f.manager) == UIM_OPERATION_OK);
  CHECK(close_fixture(&f));
  return 0;
}

int main(void) {
  CHECK(lifecycle_and_result() == 0);
  CHECK(capacity_cancel_and_completion_backpressure() == 0);
  CHECK(operation_capacity_and_stopped_cleanup() == 0);
  CHECK(sequence_credit_and_foreign_handle() == 0);
  CHECK(invalid_outputs_and_overflow() == 0);
  CHECK(budget_boundary() == 0);
  CHECK(allocation_failure_and_alignment() == 0);
  return 0;
}
