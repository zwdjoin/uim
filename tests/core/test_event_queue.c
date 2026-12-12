#include "event_queue_internal.h"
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

static int fifo(void) {
  test_allocator_t a = {0};
  uim_allocator_v1_t alloc = make_allocator(&a, UINT64_C(100000));
  uim_core_config_v1_t config = make_config();
  uim_core_t *core = NULL;
  uim_event_queue_t *q = NULL;
  uim_event_view_t view;
  size_t required, calls;
  unsigned char input[3] = {1,2,3}, out[3];
  uint64_t sequence = 1U;
  CHECK(uim_core_create(&config, &alloc, &core) == UIM_OK);
  CHECK(uim_event_queue_open(core, 3U, 3U, &q) == UIM_EVENT_QUEUE_OK);
  calls = a.calls;
  CHECK(uim_event_queue_pop(q, NULL, NULL, 0U, NULL) == UIM_EVENT_QUEUE_EMPTY);
  required = 7U;
  CHECK(uim_event_queue_pop(q, NULL, NULL, 0U, &required) == UIM_EVENT_QUEUE_EMPTY && required == 0U);
  memset(&view, 0x55, sizeof(view));
  CHECK(uim_event_queue_pop(q, &view, NULL, 0U, NULL) == UIM_EVENT_QUEUE_EMPTY && view.sequence == 0U);
  
  
  CHECK(uim_event_queue_pop(q, &view, NULL, 1U, &required) == UIM_EVENT_QUEUE_INVALID);
  for (unsigned round = 0; round < 7U; ++round) {
    for (unsigned i = 0; i < 3U; ++i) {
      input[0] = (unsigned char)i;
      CHECK(uim_event_queue_push(q, i, input, sizeof(input)) == UIM_EVENT_QUEUE_OK);
    }
    CHECK(uim_event_queue_pop(q, NULL, out, sizeof(out), &required) == UIM_EVENT_QUEUE_INVALID);
    CHECK(uim_event_queue_pop(q, &view, out, sizeof(out), NULL) == UIM_EVENT_QUEUE_INVALID);
    input[0] = 99;
    CHECK(uim_event_queue_push(q, 99, input, sizeof(input)) == UIM_EVENT_QUEUE_FULL);
    CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_BUSY && q != NULL);
    CHECK(uim_event_queue_push(q, 99, NULL, 1U) == UIM_EVENT_QUEUE_INVALID);
    CHECK(uim_event_queue_push(q, 99, input, 4U) == UIM_EVENT_QUEUE_TOO_LARGE);
    for (unsigned i = 0; i < 3U; ++i) {
      memset(out, 0x55, sizeof(out));
      for (unsigned retry = 0; retry < 2U; ++retry) {
        CHECK(uim_event_queue_pop(q, &view, out, 2U, &required) == UIM_EVENT_QUEUE_TOO_SMALL);
        CHECK(required == 3U && view.type == i && view.sequence == sequence && view.payload_size == 3U);
        CHECK(out[0] == 0x55 && out[1] == 0x55 && out[2] == 0x55);
      }
      CHECK(uim_event_queue_pop(q, &view, out, 3U, &required) == UIM_EVENT_QUEUE_OK);
      CHECK(view.type == i && view.sequence == sequence++ && out[0] == i && out[1] == 2 && out[2] == 3);
    }
    CHECK(uim_event_queue_pop(q, &view, out, 3U, &required) == UIM_EVENT_QUEUE_EMPTY);
    CHECK(view.type == 0U && view.sequence == 0U && view.payload_size == 0U && required == 0U);
    CHECK(out[0] == 2 && out[1] == 2 && out[2] == 3);
  }
  CHECK(a.calls == calls && a.frees == 0U);
  CHECK(uim_event_queue_push(q, 7, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_event_queue_pop(q, &view, NULL, 0U, &required) == UIM_EVENT_QUEUE_OK);
  CHECK(view.type == 7U && view.sequence == sequence && required == 0U);
  CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK && q == NULL);
  CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_event_queue_close(NULL) == UIM_EVENT_QUEUE_INVALID);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(a.calls == a.frees && a.record_count == 0U && !a.contract_error);
  return 0;
}
static int lifetime_and_sequence(void) {
  test_allocator_t a = {0};
  uim_allocator_v1_t alloc = make_allocator(&a, UINT64_C(100000));
  uim_core_config_v1_t config = make_config();
  uim_core_t *core = NULL, *other = NULL;
  uim_event_queue_t *q = NULL, *second = NULL;
  uim_event_view_t view;
  uim_memory_stats_t before, after;
  size_t required;
  unsigned char out[3];
  unsigned char *input = malloc(3U);
  CHECK(input != NULL);
  input[0] = 8; input[1] = 9; input[2] = 10;
  CHECK(uim_core_create(&config, &alloc, &core) == UIM_OK);
  CHECK(uim_core_create(&config, &alloc, &other) == UIM_OK);
  CHECK(uim_event_queue_open(core, 1U, 3U, &q) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_event_queue_open(other, 1U, 0U, &second) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_event_queue_push(q, 3, input, 3U) == UIM_EVENT_QUEUE_OK);
  free(input);
  CHECK(uim_event_queue_pop(second, &view, NULL, 0U, &required) == UIM_EVENT_QUEUE_EMPTY);
  CHECK(uim_event_queue_push(second, 4, NULL, 1U) == UIM_EVENT_QUEUE_INVALID);
  CHECK(uim_event_queue_push(second, 4, out, 1U) == UIM_EVENT_QUEUE_TOO_LARGE);
  CHECK(uim_event_queue_push(second, 4, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_core_init(core) == UIM_OK && uim_core_start(core) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_ERR_INVALID_STATE);
  CHECK(uim_core_request_stop(core) == UIM_OK);
  CHECK(uim_core_memory_stats(core, &before) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_ERR_BUSY && core != NULL);
  CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_BUSY);
  CHECK(uim_core_memory_stats(core, &after) == UIM_OK);
  CHECK(before.committed_bytes == after.committed_bytes && before.live_objects == after.live_objects);
  CHECK(uim_event_queue_pop(q, &view, out, 3U, &required) == UIM_EVENT_QUEUE_OK);
  CHECK(view.type == 3U && view.sequence == 1U && memcmp(out, "\10\11\12", 3U) == 0);
  CHECK(uim_core_destroy(&core) == UIM_ERR_BUSY);
  CHECK(uim_event_queue_test_sequence(q, UINT64_MAX-1U));
  CHECK(!uim_event_queue_test_sequence(q, 0U));
  CHECK(uim_event_queue_push(q, 5, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(!uim_event_queue_test_sequence(q, UINT64_MAX));
  CHECK(uim_event_queue_pop(q, &view, NULL, 0U, &required) == UIM_EVENT_QUEUE_OK && view.sequence == UINT64_MAX-1U);
  CHECK(uim_event_queue_push(q, 6, NULL, 0U) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_event_queue_push(q, 7, NULL, 0U) == UIM_EVENT_QUEUE_EXHAUSTED);
  CHECK(uim_event_queue_pop(q, &view, NULL, 0U, &required) == UIM_EVENT_QUEUE_OK && view.sequence == UINT64_MAX);
  CHECK(uim_event_queue_push(q, 7, NULL, 0U) == UIM_EVENT_QUEUE_EXHAUSTED);
  CHECK(!uim_event_queue_test_sequence(q, UINT64_MAX));
  CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  CHECK(uim_event_queue_pop(second, &view, NULL, 0U, &required) == UIM_EVENT_QUEUE_OK && view.type == 4U && view.sequence == 1U);
  CHECK(uim_event_queue_close(&second) == UIM_EVENT_QUEUE_OK);
  CHECK(uim_core_destroy(&other) == UIM_OK);
  CHECK(a.record_count == 0U && a.calls == a.frees && !a.contract_error);
  return 0;
}
static int failures_and_budget(void) {
  uim_core_config_v1_t config = make_config();
  uint64_t exact;
  {
    test_allocator_t a = {0};
    uim_allocator_v1_t alloc = make_allocator(&a, UINT64_C(100000));
    uim_core_t *core = NULL;
    uim_event_queue_t *q = NULL;
    uim_memory_stats_t stats;
    CHECK(uim_core_create(&config, &alloc, &core) == UIM_OK);
    CHECK(uim_event_queue_open(NULL, 1, 0, &q) == UIM_EVENT_QUEUE_INVALID && q == NULL);
    CHECK(uim_event_queue_open(core, 0, 0, &q) == UIM_EVENT_QUEUE_INVALID && q == NULL);
    CHECK(uim_event_queue_open(core, 1, 0, NULL) == UIM_EVENT_QUEUE_INVALID);
    CHECK(uim_event_queue_open(core, SIZE_MAX, 1, &q) == UIM_EVENT_QUEUE_OVERFLOW && q == NULL);
    CHECK(uim_event_queue_open(core, 1, SIZE_MAX, &q) == UIM_EVENT_QUEUE_OVERFLOW && q == NULL);
    /* Layout addition/rounding and multiplication boundaries. */
    CHECK(uim_event_queue_open(core, 1, SIZE_MAX - sizeof(uim_event_view_t), &q) == UIM_EVENT_QUEUE_OVERFLOW);
    CHECK(uim_event_queue_open(core, SIZE_MAX/2U, 3, &q) == UIM_EVENT_QUEUE_OVERFLOW);
    {
      size_t total = 0U;
      int found = 0;
      /* The largest aligned queue layout itself fits, but CORE-002 must
         reject its additional pool header/slot metadata before allocation. */
      for (size_t delta = 0U; delta < 1024U; ++delta) {
        size_t payload = SIZE_MAX - delta;
        if (uim_event_queue_test_layout(1U, payload, &total)) {
          CHECK(total > SIZE_MAX - 1024U);
          CHECK(uim_event_queue_open(core, 1U, payload, &q) == UIM_EVENT_QUEUE_OVERFLOW);
          CHECK(q == NULL);
          found = 1;
          break;
        }
      }
      CHECK(found);
    }
    CHECK(a.calls == 1U);
    a.fail_on_call = a.calls + 1U;
    CHECK(uim_event_queue_open(core, 2, 3, &q) == UIM_EVENT_QUEUE_NO_MEMORY && q == NULL);
    a.fail_on_call = 0;
    a.misalign_on_call = a.calls + 1U;
    CHECK(uim_event_queue_open(core, 2, 3, &q) == UIM_EVENT_QUEUE_INTERNAL && q == NULL);
    a.misalign_on_call = 0;
    CHECK(uim_core_memory_stats(core, &stats) == UIM_OK && stats.live_pools == 0U && stats.live_objects == 0U);
    CHECK(uim_event_queue_open(core, 2, 3, &q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_core_memory_stats(core, &stats) == UIM_OK);
    exact = stats.committed_bytes;
    CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_core_destroy(&core) == UIM_OK);
    CHECK(a.record_count == 0U && a.frees + 1U == a.calls && !a.contract_error);
  }
  for (unsigned shortage = 0; shortage < 2U; ++shortage) {
    test_allocator_t a = {0};
    uim_allocator_v1_t alloc = make_allocator(&a, exact-shortage);
    uim_core_t *core = NULL;
    uim_event_queue_t *q = NULL;
    CHECK(uim_core_create(&config, &alloc, &core) == UIM_OK);
    CHECK(uim_event_queue_open(core, 2, 3, &q) == (shortage ? UIM_EVENT_QUEUE_BUDGET_EXCEEDED : UIM_EVENT_QUEUE_OK));
    CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_core_destroy(&core) == UIM_OK);
    CHECK(a.record_count == 0U && a.calls == a.frees && !a.contract_error);
  }
  {
    test_allocator_t a = {0};
    uim_allocator_v1_t alloc = make_allocator(&a, exact);
    uim_core_t *core = NULL;
    uim_event_queue_t *q = NULL;
    uim_pool_t *pool = NULL;
    uim_pool_config_t pc = {1U,1U,_Alignof(max_align_t)};
    CHECK(uim_core_create(&config, &alloc, &core) == UIM_OK);
    CHECK(uim_pool_open(core, &pc, &pool) == UIM_OK);
    CHECK(uim_event_queue_open(core, 2, 3, &q) == UIM_EVENT_QUEUE_BUDGET_EXCEEDED && q == NULL);
    CHECK(uim_pool_close(&pool) == UIM_OK);
    CHECK(uim_event_queue_open(core, 2, 3, &q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_pool_open(core, &pc, &pool) == UIM_ERR_BUDGET_EXCEEDED);
    CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_pool_open(core, &pc, &pool) == UIM_OK);
    CHECK(uim_pool_close(&pool) == UIM_OK);
    CHECK(uim_core_destroy(&core) == UIM_OK);
    CHECK(a.calls == a.frees && a.record_count == 0U && !a.contract_error);
  }
  {
    test_allocator_t a = {0};
    uim_allocator_v1_t alloc = make_allocator(&a, exact * 2U);
    uim_core_t *core = NULL;
    uim_event_queue_t *q = NULL;
    uim_pool_t *pool = NULL;
    uim_pool_config_t pc = {1U, sizeof(uint64_t), _Alignof(uint64_t)};
    uim_memory_stats_t base, with_pool, both, remaining;
    void *object = NULL;
    uint64_t marker = UINT64_C(0x123456789);
    uim_event_view_t view;
    size_t required;
    CHECK(uim_core_create(&config, &alloc, &core) == UIM_OK);
    CHECK(uim_core_memory_stats(core, &base) == UIM_OK);
    CHECK(uim_pool_open(core, &pc, &pool) == UIM_OK);
    CHECK(uim_pool_take(pool, &object) == UIM_OK);
    memcpy(object, &marker, sizeof(marker));
    CHECK(uim_core_memory_stats(core, &with_pool) == UIM_OK);
    CHECK(uim_event_queue_open(core, 2, 3, &q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_core_memory_stats(core, &both) == UIM_OK);
    CHECK(both.committed_bytes == with_pool.committed_bytes + exact - base.committed_bytes);
    CHECK(uim_event_queue_push(q, 42, NULL, 0) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_event_queue_pop(q, &view, NULL, 0, &required) == UIM_EVENT_QUEUE_OK && view.type == 42U);
    CHECK(uim_event_queue_close(&q) == UIM_EVENT_QUEUE_OK);
    CHECK(uim_core_memory_stats(core, &remaining) == UIM_OK);
    CHECK(remaining.committed_bytes == with_pool.committed_bytes && remaining.live_objects == 1U);
    CHECK(memcmp(object, &marker, sizeof(marker)) == 0);
    CHECK(uim_pool_release(pool, &object) == UIM_OK);
    CHECK(uim_pool_close(&pool) == UIM_OK);
    CHECK(uim_core_destroy(&core) == UIM_OK);
    CHECK(a.calls == a.frees && !a.contract_error && a.record_count == 0U);
  }
  return 0;
}
int main(void) {
  if (fifo() || lifetime_and_sequence() || failures_and_budget()) return 1;
  puts("PASS core_event_queue");
  return 0;
}
