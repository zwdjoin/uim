#include "device_internal.h"
#include "memory_internal.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uchar.h>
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

static uim_pool_config_t make_pool(size_t capacity, size_t object_size,
                                   size_t alignment) {
  uim_pool_config_t config;
  config.capacity = capacity;
  config.object_size = object_size;
  config.alignment = alignment;
  return config;
}

static int check_empty_allocator(const test_allocator_t *allocator) {
  return allocator->record_count == 0U && allocator->contract_error == 0;
}

static int stats_equal(const uim_memory_stats_t *left,
                       const uim_memory_stats_t *right) {
  return left->budget_bytes == right->budget_bytes &&
         left->committed_bytes == right->committed_bytes &&
         left->live_pools == right->live_pools &&
         left->live_objects == right->live_objects &&
         left->high_water_objects == right->high_water_objects;
}

static int test_capacity_and_invalid_release(void) {
  test_allocator_t context = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t allocator = make_allocator(&context, UINT64_C(65536));
  uim_core_t *core = NULL;
  uim_pool_t *pool = NULL;
  uim_pool_t *other_pool = NULL;
  uim_pool_config_t pool_config = make_pool(3U, sizeof(uint64_t),
                                            _Alignof(uint64_t));
  uim_memory_stats_t stats;
  void *items[3] = {NULL, NULL, NULL};
  void *other = NULL;
  unsigned char external[sizeof(uint64_t)] = {0};
  void *out;
  void *stale;
  size_t i;

  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_pool_open(core, &pool_config, &pool) == UIM_OK);
  CHECK(uim_pool_open(core, &pool_config, &other_pool) == UIM_OK);
  for (i = 0U; i < 3U; ++i) {
    CHECK(uim_pool_take(pool, &items[i]) == UIM_OK);
    CHECK((uintptr_t)items[i] % _Alignof(uint64_t) == 0U);
    CHECK(*(uint64_t *)items[i] == 0U);
    *(uint64_t *)items[i] = UINT64_C(0x12340000) + (uint64_t)i;
  }
  out = NULL;
  CHECK(uim_pool_take(pool, &out) == UIM_ERR_OUT_OF_MEMORY);
  CHECK(out == NULL);
  for (i = 0U; i < 3U; ++i) {
    CHECK(*(uint64_t *)items[i] == UINT64_C(0x12340000) + (uint64_t)i);
  }
  CHECK(uim_pool_take(other_pool, &other) == UIM_OK);
  out = items[0];
  CHECK(uim_pool_take(pool, &out) == UIM_ERR_OUTPUT_NOT_EMPTY);
  CHECK(out == items[0]);

  out = external;
  CHECK(uim_pool_release(pool, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(out == external);
  out = (unsigned char *)items[1] + 1U;
  CHECK(uim_pool_release(pool, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(out == (unsigned char *)items[1] + 1U);
  out = other;
  CHECK(uim_pool_release(pool, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(out == other && *(uint64_t *)other == 0U);
  CHECK(uim_pool_close(&pool) == UIM_ERR_BUSY);
  CHECK(pool != NULL);

  stale = items[0];
  CHECK(uim_pool_release(pool, &items[0]) == UIM_OK);
  CHECK(items[0] == NULL);
  out = stale;
  CHECK(uim_pool_release(pool, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(out == stale);
  CHECK(uim_pool_take(pool, &items[0]) == UIM_OK);
  CHECK((void *)items[0] == stale);
  CHECK(*(uint64_t *)items[0] == 0U);
  *(uint64_t *)items[0] = UINT64_C(99);
  CHECK(uim_pool_release(pool, &items[0]) == UIM_OK);
  CHECK(uim_pool_release(pool, &items[1]) == UIM_OK);
  CHECK(uim_pool_release(pool, &items[2]) == UIM_OK);
  CHECK(uim_pool_release(other_pool, &other) == UIM_OK);
  CHECK(uim_pool_release(pool, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_memory_stats(core, &stats) == UIM_OK);
  CHECK(stats.live_pools == 2U && stats.live_objects == 0U);
  CHECK(stats.high_water_objects == 4U);
  CHECK(uim_pool_close(&other_pool) == UIM_OK && other_pool == NULL);
  CHECK(uim_pool_close(&pool) == UIM_OK && pool == NULL);
  CHECK(uim_core_destroy(&core) == UIM_OK && core == NULL);
  CHECK(check_empty_allocator(&context));
  return 0;
}

static int test_capacity_boundary(size_t capacity) {
  test_allocator_t context = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t allocator = make_allocator(&context, UINT64_C(65536));
  uim_core_t *core = NULL;
  uim_pool_t *pool = NULL;
  uim_pool_config_t config = make_pool(capacity, sizeof(uint32_t),
                                      _Alignof(uint32_t));
  void *objects[8] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
  void *extra = NULL;
  size_t i;
  size_t j;
  CHECK(capacity > 0U && capacity <= 8U);
  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &pool) == UIM_OK);
  for (i = 0U; i < capacity; ++i) {
    CHECK(uim_pool_take(pool, &objects[i]) == UIM_OK);
    for (j = 0U; j < i; ++j) {
      CHECK(objects[j] != objects[i]);
    }
  }
  CHECK(uim_pool_take(pool, &extra) == UIM_ERR_OUT_OF_MEMORY);
  CHECK(extra == NULL);
  for (i = 0U; i < capacity; ++i) {
    CHECK(uim_pool_release(pool, &objects[i]) == UIM_OK);
  }
  CHECK(uim_pool_close(&pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(check_empty_allocator(&context));
  return 0;
}

static int test_typed_natural_alignment(void) {
  test_allocator_t context = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t allocator = make_allocator(&context, UINT64_C(65536));
  uim_core_t *core = NULL;
  uim_pool_t *pool = NULL;
  uim_pool_config_t config = make_pool(1U, sizeof(naturally_aligned_payload_t),
                                      _Alignof(naturally_aligned_payload_t));
  void *storage = NULL;
  naturally_aligned_payload_t *payload;
  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &pool) == UIM_OK);
  CHECK(uim_pool_take(pool, &storage) == UIM_OK);
  CHECK((uintptr_t)storage % _Alignof(naturally_aligned_payload_t) == 0U);
  payload = (naturally_aligned_payload_t *)storage;
  payload->measurement = 4.25L;
  payload->tag = UINT32_C(0x5a17);
  CHECK(payload->measurement == 4.25L && payload->tag == UINT32_C(0x5a17));
  CHECK(uim_pool_release(pool, &storage) == UIM_OK);
  CHECK(uim_pool_close(&pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(check_empty_allocator(&context));
  return 0;
}

static int test_layout_and_allocator_failures(void) {
  test_allocator_t context = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t allocator = make_allocator(&context, UINT64_C(65536));
  uim_core_t *core = NULL;
  uim_pool_t *pool = NULL;
  uim_pool_config_t config = make_pool(1U, 8U, _Alignof(uint64_t));
  uim_pool_config_t invalid;
  uim_memory_stats_t before;
  uim_memory_stats_t after;
  void *out = NULL;
  size_t calls;
  size_t frees_before_misalignment;
  size_t alignments[] = {
      _Alignof(_Bool), _Alignof(char), _Alignof(signed char),
      _Alignof(unsigned char), _Alignof(short), _Alignof(unsigned short),
      _Alignof(int), _Alignof(unsigned int), _Alignof(long),
      _Alignof(unsigned long), _Alignof(long long),
      _Alignof(unsigned long long), _Alignof(wchar_t), _Alignof(char16_t),
      _Alignof(char32_t), _Alignof(float), _Alignof(double),
      _Alignof(long double), _Alignof(void *), _Alignof(max_align_t)};
  size_t i;
  size_t alignment_count = sizeof(alignments) / sizeof(alignments[0]);

  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_core_memory_stats(core, &before) == UIM_OK);
  CHECK(uim_pool_open(NULL, &config, &pool) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_open(core, NULL, &pool) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_open(core, &config, NULL) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_take(NULL, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_take(NULL, NULL) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_release(NULL, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_release(NULL, NULL) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_close(NULL) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_memory_stats(NULL, &after) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_memory_stats(core, NULL) == UIM_ERR_INVALID_ARGUMENT);
  {
    uim_pool_t *nonempty = (uim_pool_t *)core;
    CHECK(uim_pool_open(core, &config, &nonempty) == UIM_ERR_OUTPUT_NOT_EMPTY);
    CHECK((void *)nonempty == (void *)core);
  }
  invalid = make_pool(0U, 8U, 1U);
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  invalid = make_pool(1U, 0U, 1U);
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  invalid = make_pool(1U, 8U, 0U);
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  invalid = make_pool(1U, 8U, _Alignof(max_align_t) + 1U);
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  invalid = make_pool(SIZE_MAX, SIZE_MAX, _Alignof(max_align_t));
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  invalid = make_pool(1U, SIZE_MAX, _Alignof(max_align_t));
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  invalid = make_pool(SIZE_MAX / 2U, 8U, _Alignof(max_align_t));
  CHECK(uim_pool_open(core, &invalid, &pool) == UIM_ERR_INVALID_ARGUMENT);
  calls = context.calls;
  for (i = 0U; i < alignment_count; ++i) {
    uim_pool_config_t alignment_config = make_pool(1U, 16U, alignments[i]);
    uim_pool_t *alignment_pool = NULL;
    void *object = NULL;
    CHECK(uim_pool_open(core, &alignment_config, &alignment_pool) == UIM_OK);
    CHECK(uim_pool_take(alignment_pool, &object) == UIM_OK);
    CHECK((uintptr_t)object % alignments[i] == 0U);
    CHECK(uim_pool_release(alignment_pool, &object) == UIM_OK);
    CHECK(uim_pool_close(&alignment_pool) == UIM_OK);
  }
  CHECK(context.calls == calls + alignment_count);
  CHECK(uim_core_memory_stats(core, &after) == UIM_OK);
  CHECK(after.high_water_objects == 1U);
  before = after;

  context.fail_on_call = context.calls + 1U;
  CHECK(uim_pool_open(core, &config, &pool) == UIM_ERR_OUT_OF_MEMORY);
  CHECK(pool == NULL);
  CHECK(uim_core_memory_stats(core, &after) == UIM_OK);
  CHECK(stats_equal(&before, &after));
  context.fail_on_call = 0U;

  context.misalign_on_call = context.calls + 1U;
  frees_before_misalignment = context.frees;
  CHECK(uim_pool_open(core, &config, &pool) == UIM_ERR_INTERNAL);
  CHECK(pool == NULL);
  CHECK(context.frees == frees_before_misalignment + 1U &&
        context.record_count == 1U);
  context.misalign_on_call = 0U;
  CHECK(uim_core_memory_stats(core, &after) == UIM_OK);
  CHECK(stats_equal(&before, &after));

  CHECK(uim_pool_open(core, &config, &pool) == UIM_OK);
  CHECK(uim_pool_release(pool, &out) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_pool_take(pool, &out) == UIM_OK);
  CHECK(out != NULL);
  CHECK(uim_pool_release(pool, &out) == UIM_OK && out == NULL);
  CHECK(uim_pool_close(&pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(check_empty_allocator(&context));
  return 0;
}

static int test_exact_budget_and_instance_isolation(void) {
  test_allocator_t probe_context = {0};
  test_allocator_t exact_context = {0};
  test_allocator_t short_context = {0};
  test_allocator_t context_a = {0};
  test_allocator_t context_b = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t probe_allocator = make_allocator(&probe_context, UINT64_MAX);
  uim_core_t *probe = NULL;
  uim_pool_t *probe_pool = NULL;
  uim_pool_config_t pool_config = make_pool(2U, 24U, _Alignof(max_align_t));
  uint64_t exact_budget;
  uim_allocator_v1_t exact_allocator;
  uim_allocator_v1_t short_allocator;
  uim_core_t *exact_core = NULL;
  uim_pool_t *exact_pool = NULL;
  uim_core_t *short_core = NULL;
  uim_pool_t *short_pool = NULL;
  uim_allocator_v1_t allocator_a = make_allocator(&context_a, UINT64_C(65536));
  uim_allocator_v1_t allocator_b = make_allocator(&context_b, UINT64_C(65536));
  uim_core_t *core_a = NULL;
  uim_core_t *core_b = NULL;
  uim_pool_t *pool_a = NULL;
  uim_pool_t *pool_b = NULL;
  void *object_a = NULL;
  void *object_b = NULL;
  uim_memory_stats_t stats_before;
  uim_memory_stats_t stats_after;

  CHECK(uim_core_create(&core_config, &probe_allocator, &probe) == UIM_OK);
  CHECK(uim_pool_open(probe, &pool_config, &probe_pool) == UIM_OK);
  CHECK(probe_context.record_count == 2U);
  exact_budget = (uint64_t)probe_context.records[0].size +
                 (uint64_t)probe_context.records[1].size;
  CHECK(uim_core_destroy(&probe) == UIM_OK);
  CHECK(check_empty_allocator(&probe_context));

  exact_allocator = make_allocator(&exact_context, exact_budget);
  CHECK(uim_core_create(&core_config, &exact_allocator, &exact_core) == UIM_OK);
  CHECK(uim_pool_open(exact_core, &pool_config, &exact_pool) == UIM_OK);
  CHECK(uim_core_memory_stats(exact_core, &stats_before) == UIM_OK);
  CHECK(stats_before.committed_bytes == exact_budget);
  CHECK(uim_core_destroy(&exact_core) == UIM_OK);
  CHECK(check_empty_allocator(&exact_context));

  short_allocator = make_allocator(&short_context, exact_budget - UINT64_C(1));
  CHECK(uim_core_create(&core_config, &short_allocator, &short_core) == UIM_OK);
  CHECK(uim_pool_open(short_core, &pool_config, &short_pool) ==
        UIM_ERR_BUDGET_EXCEEDED);
  CHECK(short_pool == NULL && short_context.calls == 1U);
  CHECK(uim_core_destroy(&short_core) == UIM_OK);
  CHECK(check_empty_allocator(&short_context));

  CHECK(uim_core_create(&core_config, &allocator_a, &core_a) == UIM_OK);
  CHECK(uim_core_create(&core_config, &allocator_b, &core_b) == UIM_OK);
  CHECK(uim_pool_open(core_a, &pool_config, &pool_a) == UIM_OK);
  CHECK(uim_pool_open(core_b, &pool_config, &pool_b) == UIM_OK);
  CHECK(uim_pool_take(pool_a, &object_a) == UIM_OK);
  CHECK(uim_pool_take(pool_b, &object_b) == UIM_OK);
  CHECK(uim_core_memory_stats(core_b, &stats_before) == UIM_OK);
  context_a.fail_on_call = context_a.calls + 1U;
  {
    uim_pool_t *failed_pool = NULL;
    CHECK(uim_pool_open(core_a, &pool_config, &failed_pool) ==
          UIM_ERR_OUT_OF_MEMORY);
    CHECK(failed_pool == NULL);
  }
  CHECK(uim_core_memory_stats(core_b, &stats_after) == UIM_OK);
  CHECK(stats_equal(&stats_before, &stats_after));
  CHECK(*(unsigned char *)object_b == 0U);
  CHECK(*(unsigned char *)object_a == 0U);
  CHECK(uim_pool_release(pool_b, &object_b) == UIM_OK);
  CHECK(uim_core_destroy(&core_a) == UIM_ERR_BUSY);
  CHECK(core_a != NULL && pool_a != NULL);
  CHECK(uim_pool_release(pool_a, &object_a) == UIM_OK);
  CHECK(uim_pool_close(&pool_a) == UIM_OK);
  CHECK(uim_core_destroy(&core_a) == UIM_OK);
  CHECK(uim_pool_close(&pool_b) == UIM_OK);
  CHECK(uim_core_destroy(&core_b) == UIM_OK);
  CHECK(check_empty_allocator(&context_a) && check_empty_allocator(&context_b));
  return 0;
}

static int test_owner_destroy_preflight(void) {
  test_allocator_t context = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t allocator = make_allocator(&context, UINT64_C(65536));
  uim_pool_config_t config = make_pool(1U, sizeof(uint32_t),
                                      _Alignof(uint32_t));
  uim_core_t *core = NULL;
  uim_pool_t *empty_pool = NULL;
  uim_pool_t *live_pool = NULL;
  void *live_object = NULL;
  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &empty_pool) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &live_pool) == UIM_OK);
  CHECK(uim_pool_take(live_pool, &live_object) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_ERR_BUSY);
  CHECK(core != NULL && empty_pool != NULL && live_pool != NULL);
  CHECK(context.record_count == 3U && context.frees == 0U);
  CHECK(uim_pool_release(live_pool, &live_object) == UIM_OK);
  {
    uint64_t saved_budget = core->budget_used;
    size_t saved_pools = core->live_pools;
    core->budget_used += UINT64_C(1);
    CHECK(uim_core_destroy(&core) == UIM_ERR_INTERNAL);
    CHECK(core != NULL && context.record_count == 3U && context.frees == 0U);
    core->budget_used = saved_budget;
    core->live_pools -= 1U;
    CHECK(uim_core_destroy(&core) == UIM_ERR_INTERNAL);
    CHECK(core != NULL && context.record_count == 3U && context.frees == 0U);
    core->live_pools = saved_pools;
  }
  CHECK(uim_core_destroy(&core) == UIM_OK && core == NULL);
  empty_pool = NULL;
  live_pool = NULL;
  CHECK(check_empty_allocator(&context));
  return 0;
}

static int test_owner_lifecycle_states(void) {
  test_allocator_t context = {0};
  uim_core_config_v1_t core_config = make_config();
  uim_allocator_v1_t allocator = make_allocator(&context, UINT64_C(65536));
  uim_pool_config_t config = make_pool(1U, sizeof(uint32_t),
                                      _Alignof(uint32_t));
  uim_core_t *core = NULL;
  uim_pool_t *pool = NULL;

  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  pool = NULL; /* Core destruction invalidates all borrowed pool aliases. */

  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_core_init(core) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &pool) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  pool = NULL;

  CHECK(uim_core_create(&core_config, &allocator, &core) == UIM_OK);
  CHECK(uim_core_init(core) == UIM_OK);
  CHECK(uim_core_start(core) == UIM_OK);
  CHECK(uim_pool_open(core, &config, &pool) == UIM_OK);
  CHECK(uim_core_request_stop(core) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  pool = NULL;
  CHECK(check_empty_allocator(&context));
  return 0;
}

int main(void) {
  CHECK(test_capacity_and_invalid_release() == 0);
  CHECK(test_capacity_boundary(1U) == 0);
  CHECK(test_capacity_boundary(8U) == 0);
  CHECK(test_typed_natural_alignment() == 0);
  CHECK(test_layout_and_allocator_failures() == 0);
  CHECK(test_exact_budget_and_instance_isolation() == 0);
  CHECK(test_owner_destroy_preflight() == 0);
  CHECK(test_owner_lifecycle_states() == 0);
  puts("PASS core_memory: capacity/reuse, checked layout, budget, failures, "
       "isolation and atomic destroy preflight");
  return 0;
}
