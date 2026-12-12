#include "handle_internal.h"
#include "device_internal.h"
#include "memory_internal.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);   \
      return 1;                                                                \
    }                                                                          \
  } while (0)

#define MAX_RECORDS 64U

typedef struct naturally_aligned_payload {
  long double measurement;
  uint32_t tag;
} naturally_aligned_payload_t;

typedef struct allocation_record {
  void *returned;
  void *raw;
  size_t size;
  size_t alignment;
} allocation_record_t;

typedef struct test_allocator {
  size_t calls;
  size_t frees;
  size_t fail_on_call;
  size_t misalign_on_call;
  size_t record_count;
  int contract_error;
  allocation_record_t records[MAX_RECORDS];
} test_allocator_t;

static void *test_allocate(void *context, size_t size, size_t alignment) {
  test_allocator_t *allocator = (test_allocator_t *)context;
  void *raw;
  void *returned;
  size_t index;
  ++allocator->calls;
  if (allocator->calls == allocator->fail_on_call) {
    return NULL;
  }
  if (size == 0U || alignment == 0U || allocator->record_count >= MAX_RECORDS) {
    allocator->contract_error = 1;
    return NULL;
  }
  raw = malloc(size + 1U);
  if (raw == NULL) {
    return NULL;
  }
  returned = raw;
  if (allocator->calls == allocator->misalign_on_call) {
    returned = (unsigned char *)raw + 1U;
  }
  if (allocator->calls != allocator->misalign_on_call &&
      (uintptr_t)returned % alignment != 0U) {
    allocator->contract_error = 1;
  }
  index = allocator->record_count++;
  allocator->records[index].returned = returned;
  allocator->records[index].raw = raw;
  allocator->records[index].size = size;
  allocator->records[index].alignment = alignment;
  return returned;
}

static void test_deallocate(void *context, void *ptr, size_t size,
                            size_t alignment) {
  test_allocator_t *allocator = (test_allocator_t *)context;
  size_t i;
  for (i = 0U; i < allocator->record_count; ++i) {
    if (allocator->records[i].returned == ptr) {
      if (allocator->records[i].size != size ||
          allocator->records[i].alignment != alignment) {
        allocator->contract_error = 1;
      }
      free(allocator->records[i].raw);
      allocator->records[i] = allocator->records[allocator->record_count - 1U];
      --allocator->record_count;
      ++allocator->frees;
      return;
    }
  }
  allocator->contract_error = 1;
}

static uim_core_config_v1_t make_config(void) {
  uim_core_config_v1_t config = {0};
  config.struct_size = (uint32_t)sizeof(config);
  config.abi_version = UIM_ABI_VERSION_1;
  return config;
}

static uim_allocator_v1_t make_allocator(test_allocator_t *context,
                                         uint64_t budget) {
  uim_allocator_v1_t allocator = {0};
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = context;
  allocator.allocate = test_allocate;
  allocator.deallocate = test_deallocate;
  allocator.instance_budget_bytes = budget;
  return allocator;
}

static int basic_and_stale(void) {
  test_allocator_t a = {0};
  uim_allocator_v1_t allocator = make_allocator(&a, UINT64_C(100000));
  uim_core_config_v1_t config = make_config();
  uim_core_t *core = NULL;
  uim_handle_registry_t *r = NULL, *other = NULL;
  uim_handle_t h, foreign, newer, bad, untouched = {17U, 18U, 19U};
  uim_memory_stats_t before, after;
  int object = 41, replacement = 55;
  void *out = &replacement;
  size_t calls;
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  CHECK(uim_handle_registry_open(core, 1U, &r) == UIM_HANDLE_OK);
  CHECK(uim_handle_registry_open(core, 1U, &other) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(r, &object, &h) == UIM_HANDLE_OK);
  CHECK(h.instance_domain != 0U && h.slot == 0U && h.generation == 1U);
  CHECK(uim_handle_bind(other, &replacement, &foreign) == UIM_HANDLE_OK);
  CHECK(h.instance_domain != foreign.instance_domain);
  CHECK(uim_core_memory_stats(core, &before) == UIM_OK);
  calls = a.calls;
  CHECK(uim_handle_bind(r, &replacement, &untouched) == UIM_HANDLE_FULL);
  CHECK(untouched.instance_domain == 17U && untouched.slot == 18U && untouched.generation == 19U);
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_BUSY && r != NULL);
  CHECK(uim_core_destroy(&core) == UIM_ERR_BUSY && core != NULL);
  CHECK(uim_handle_resolve(r, h, &out) == UIM_HANDLE_OK && out == &object);
  CHECK(uim_handle_resolve(other, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  out = &object;
  CHECK(uim_handle_release(other, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_resolve(r, foreign, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_release(r, foreign, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  for (unsigned i = 0U; i < 5U; ++i) {
    bad = h;
    switch (i) {
      case 0: bad.instance_domain = 0U; break;
      case 1: bad.instance_domain = foreign.instance_domain; break;
      case 2: bad.slot = UINT32_MAX; break;
      case 3: bad.generation = 0U; break;
      default: ++bad.generation; break;
    }
    out = &object;
    CHECK(uim_handle_resolve(r, bad, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
    out = &object;
    CHECK(uim_handle_release(r, bad, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  }
  CHECK(uim_handle_release(r, h, &out) == UIM_HANDLE_OK && out == &object);
  CHECK(uim_handle_release(r, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_bind(r, &replacement, &newer) == UIM_HANDLE_OK);
  CHECK(newer.slot == h.slot && newer.generation > h.generation);
  CHECK(uim_handle_resolve(r, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_release(r, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_resolve(r, newer, &out) == UIM_HANDLE_OK && out == &replacement);
  CHECK(replacement == 55 && object == 41 && a.calls == calls);
  CHECK(uim_core_memory_stats(core, &after) == UIM_OK);
  CHECK(before.committed_bytes == after.committed_bytes && before.live_objects == after.live_objects);
  CHECK(uim_handle_bind(NULL, &object, &h) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_bind(r, NULL, &h) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_bind(r, &object, NULL) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_resolve(r, newer, NULL) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_release(r, newer, NULL) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_resolve(NULL, newer, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_release(NULL, newer, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_registry_close(NULL) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_release(r, newer, &out) == UIM_HANDLE_OK && out == &replacement);
  CHECK(uim_handle_release(other, foreign, &out) == UIM_HANDLE_OK && out == &replacement);
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK && r == NULL);
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK);
  CHECK(uim_handle_registry_close(&other) == UIM_HANDLE_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(a.record_count == 0U && a.calls == a.frees && !a.contract_error);

  /* A new Core/registry cannot accept a previous Core's handle, even when
     slot and generation match; identity is not allocator-address identity. */
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  CHECK(uim_handle_registry_open(core, 1U, &r) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(r, &object, &newer) == UIM_HANDLE_OK);
  CHECK(newer.slot == h.slot && newer.generation == h.generation && newer.instance_domain != h.instance_domain);
  CHECK(uim_handle_resolve(r, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_release(r, h, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_release(r, newer, &out) == UIM_HANDLE_OK);
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(a.record_count == 0U && !a.contract_error);
  return 0;
}

static int generation_retirement(void) {
  test_allocator_t a = {0};
  uim_allocator_v1_t allocator = make_allocator(&a, UINT64_C(100000));
  uim_core_config_v1_t config = make_config();
  uim_core_t *core = NULL;
  uim_handle_registry_t *r = NULL;
  uim_handle_t h, live, newer, old;
  int object = 3;
  void *out = NULL;
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  CHECK(uim_handle_registry_open(core, 2U, &r) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(r, &object, &h) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(r, &object, &live) == UIM_HANDLE_OK);
  CHECK(uim_handle_test_generation(r, &h, UINT64_MAX) == UIM_HANDLE_OK);
  old = h;
  CHECK(uim_handle_release(r, h, &out) == UIM_HANDLE_OK && out == &object);
  CHECK(uim_handle_bind(r, &object, &newer) == UIM_HANDLE_FULL);
  CHECK(uim_handle_release(r, live, &out) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(r, &object, &newer) == UIM_HANDLE_OK);
  CHECK(newer.slot != h.slot && newer.slot == live.slot);
  CHECK(uim_handle_resolve(r, old, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_release(r, old, &out) == UIM_HANDLE_INVALID_HANDLE && out == NULL);
  CHECK(uim_handle_test_generation(r, &newer, UINT64_MAX) == UIM_HANDLE_OK);
  CHECK(uim_handle_release(r, newer, &out) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(r, &object, &h) == UIM_HANDLE_EXHAUSTED);
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(!a.contract_error && a.record_count == 0U);
  return 0;
}

static int layout_budget_and_failures(void) {
  test_allocator_t a = {0};
  uim_allocator_v1_t allocator = make_allocator(&a, UINT64_C(100000));
  uim_core_config_v1_t config = make_config();
  uim_core_t *core = NULL;
  uim_handle_registry_t *r = NULL, *extra = NULL;
  uim_pool_t *pool = NULL;
  uim_pool_config_t pc = {1U, 32U, _Alignof(max_align_t)};
  uim_memory_stats_t initial, after_registry, after_pool, stats;
  uint64_t registry_bytes, pool_bytes;
  uim_handle_t h;
  int value = 17;
  void *out = NULL;
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  CHECK(uim_core_memory_stats(core, &initial) == UIM_OK);
  CHECK(uim_handle_registry_open(NULL, 2U, &r) == UIM_HANDLE_INVALID && r == NULL);
  CHECK(uim_handle_registry_open(core, 0U, &r) == UIM_HANDLE_INVALID && r == NULL);
  CHECK(uim_handle_registry_open(core, 2U, NULL) == UIM_HANDLE_INVALID);
  CHECK(uim_handle_registry_open(core, SIZE_MAX, &r) == UIM_HANDLE_OVERFLOW && r == NULL);
  CHECK(uim_handle_registry_open(core, 2U, &r) == UIM_HANDLE_OK);
  CHECK(uim_core_memory_stats(core, &after_registry) == UIM_OK);
  registry_bytes = after_registry.committed_bytes - initial.committed_bytes;
  CHECK(uim_pool_open(core, &pc, &pool) == UIM_OK);
  CHECK(uim_core_memory_stats(core, &after_pool) == UIM_OK);
  pool_bytes = after_pool.committed_bytes - after_registry.committed_bytes;
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK);
  CHECK(uim_pool_close(&pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  for (unsigned shortfall = 0U; shortfall < 2U; ++shortfall) {
    allocator.instance_budget_bytes = initial.committed_bytes + registry_bytes - shortfall;
    CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
    CHECK(uim_handle_registry_open(core, 2U, &r) == (shortfall ? UIM_HANDLE_BUDGET_EXCEEDED : UIM_HANDLE_OK));
    CHECK(shortfall == 0U || r == NULL);
    CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK);
    CHECK(uim_core_memory_stats(core, &stats) == UIM_OK && stats.committed_bytes == initial.committed_bytes);
    CHECK(uim_core_destroy(&core) == UIM_OK);
  }
  allocator.instance_budget_bytes = initial.committed_bytes + registry_bytes + pool_bytes;
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  CHECK(uim_handle_registry_open(core, 2U, &r) == UIM_HANDLE_OK);
  CHECK(uim_pool_open(core, &pc, &pool) == UIM_OK);
  CHECK(uim_handle_registry_open(core, 2U, &extra) == UIM_HANDLE_BUDGET_EXCEEDED && extra == NULL);
  CHECK(uim_handle_bind(r, &value, &h) == UIM_HANDLE_OK);
  CHECK(uim_pool_take(pool, &out) == UIM_OK);
  CHECK(uim_pool_release(pool, &out) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_ERR_BUSY && core != NULL);
  CHECK(uim_handle_resolve(r, h, &out) == UIM_HANDLE_OK && out == &value);
  CHECK(uim_handle_release(r, h, &out) == UIM_HANDLE_OK);
  CHECK(uim_handle_registry_close(&r) == UIM_HANDLE_OK);
  CHECK(uim_core_memory_stats(core, &stats) == UIM_OK);
  CHECK(stats.committed_bytes == initial.committed_bytes + pool_bytes && stats.live_pools == 1U);
  out = NULL;
  CHECK(uim_pool_take(pool, &out) == UIM_OK);
  CHECK(uim_pool_release(pool, &out) == UIM_OK);
  CHECK(uim_pool_close(&pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  allocator.instance_budget_bytes = UINT64_C(100000);
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  a.fail_on_call = a.calls + 1U;
  CHECK(uim_handle_registry_open(core, 2U, &r) == UIM_HANDLE_NO_MEMORY && r == NULL);
  CHECK(uim_core_memory_stats(core, &stats) == UIM_OK && stats.committed_bytes == initial.committed_bytes);
  a.fail_on_call = 0U;
  a.misalign_on_call = a.calls + 1U;
  CHECK(uim_handle_registry_open(core, 2U, &r) == UIM_HANDLE_INTERNAL && r == NULL);
  CHECK(uim_core_memory_stats(core, &stats) == UIM_OK && stats.committed_bytes == initial.committed_bytes);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(a.record_count == 0U && !a.contract_error);
  return 0;
}

static int domain_exhaustion_last(void) {
  test_allocator_t a = {0};
  uim_allocator_v1_t allocator = make_allocator(&a, UINT64_C(100000));
  uim_core_config_v1_t config = make_config();
  uim_core_t *core = NULL;
  uim_handle_registry_t *last = NULL, *failed = NULL;
  uim_handle_t h;
  uim_memory_stats_t before, after;
  int object = 9;
  void *out = NULL;
  CHECK(uim_core_create(&config, &allocator, &core) == UIM_OK);
  CHECK(uim_handle_test_advance_domain(UINT64_MAX - 1U));
  CHECK(uim_handle_registry_open(core, 1U, &last) == UIM_HANDLE_OK);
  CHECK(uim_handle_bind(last, &object, &h) == UIM_HANDLE_OK && h.instance_domain == UINT64_MAX);
  CHECK(uim_core_memory_stats(core, &before) == UIM_OK);
  CHECK(uim_handle_registry_open(core, 1U, &failed) == UIM_HANDLE_EXHAUSTED && failed == NULL);
  CHECK(uim_core_memory_stats(core, &after) == UIM_OK);
  CHECK(before.committed_bytes == after.committed_bytes && before.live_objects == after.live_objects && before.live_pools == after.live_pools);
  CHECK(uim_handle_resolve(last, h, &out) == UIM_HANDLE_OK && out == &object);
  CHECK(uim_handle_release(last, h, &out) == UIM_HANDLE_OK);
  CHECK(uim_handle_registry_close(&last) == UIM_HANDLE_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(!a.contract_error && a.record_count == 0U);
  return 0;
}

int main(void) {
  CHECK(basic_and_stale() == 0);
  CHECK(generation_retirement() == 0);
  CHECK(layout_budget_and_failures() == 0);
  CHECK(domain_exhaustion_last() == 0);
  puts("CORE-003 handle contract checks passed");
  return 0;
}
