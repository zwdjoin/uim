#include "uim/core.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);   \
      return 1;                                                                \
    }                                                                          \
  } while (0)

typedef struct allocation_record {
  void *ptr;
  size_t size;
  size_t alignment;
} allocation_record_t;

typedef struct test_allocator {
  size_t calls;
  size_t frees;
  size_t fail_on_call;
  size_t record_count;
  int contract_error;
  allocation_record_t records[8];
} test_allocator_t;

static void *test_allocate(void *context, size_t size, size_t alignment) {
  test_allocator_t *allocator = (test_allocator_t *)context;
  void *ptr;
  size_t i;

  ++allocator->calls;
  if (allocator->fail_on_call != 0U &&
      allocator->calls == allocator->fail_on_call) {
    return NULL;
  }
  if (size == 0U || alignment == 0U || allocator->record_count >= 8U) {
    allocator->contract_error = 1;
    return NULL;
  }
  ptr = malloc(size);
  if (ptr == NULL) {
    return NULL;
  }
  if (((uintptr_t)ptr % alignment) != 0U) {
    allocator->contract_error = 1;
  }
  i = allocator->record_count++;
  allocator->records[i].ptr = ptr;
  allocator->records[i].size = size;
  allocator->records[i].alignment = alignment;
  return ptr;
}

static void test_deallocate(void *context, void *ptr, size_t size,
                            size_t alignment) {
  test_allocator_t *allocator = (test_allocator_t *)context;
  size_t i;

  for (i = 0U; i < allocator->record_count; ++i) {
    if (allocator->records[i].ptr == ptr) {
      if (allocator->records[i].size != size ||
          allocator->records[i].alignment != alignment) {
        allocator->contract_error = 1;
      }
      allocator->records[i] = allocator->records[allocator->record_count - 1U];
      --allocator->record_count;
      ++allocator->frees;
      free(ptr);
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

static int check_state(const uim_core_t *core, uim_core_state_t expected) {
  uim_core_state_t actual = UINT32_MAX;
  if (uim_core_get_state(core, &actual) != UIM_OK) {
    return 0;
  }
  return actual == expected;
}

int main(void) {
  test_allocator_t alloc_a = {0};
  test_allocator_t alloc_b = {0};
  test_allocator_t alloc_c = {0};
  test_allocator_t alloc_d = {0};
  test_allocator_t alloc_fail = {0};
  test_allocator_t alloc_budget = {0};
  uim_core_config_v1_t config = make_config();
  uim_allocator_v1_t allocator_a = make_allocator(&alloc_a, UINT64_C(4096));
  uim_allocator_v1_t allocator_b = make_allocator(&alloc_b, UINT64_C(4096));
  uim_allocator_v1_t allocator_c = make_allocator(&alloc_c, UINT64_C(4096));
  uim_allocator_v1_t allocator_d = make_allocator(&alloc_d, UINT64_C(4096));
  uim_allocator_v1_t allocator_fail =
      make_allocator(&alloc_fail, UINT64_C(4096));
  uim_allocator_v1_t allocator_budget =
      make_allocator(&alloc_budget, UINT64_C(1));
  uim_allocator_v1_t bad_allocator = allocator_a;
  uim_core_config_v1_t bad_config = config;
  uim_core_t *a = NULL;
  uim_core_t *b = NULL;
  uim_core_t *c = NULL;
  uim_core_t *d = NULL;
  uim_core_t *failed = NULL;
  uim_core_t *budget_limited = NULL;
  uim_core_t *existing;
  uim_status_t status;

  CHECK(uim_core_abi_version() == UIM_ABI_VERSION_1);
  CHECK(uim_core_create(NULL, &allocator_a, &a) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_create(&config, &allocator_a, NULL) ==
        UIM_ERR_INVALID_ARGUMENT);
  bad_config.abi_version += 1U;
  CHECK(uim_core_create(&bad_config, &allocator_a, &a) ==
        UIM_ERR_ABI_MISMATCH);
  bad_config = config;
  bad_config.struct_size -= 1U;
  CHECK(uim_core_create(&bad_config, &allocator_a, &a) ==
        UIM_ERR_ABI_MISMATCH);
  bad_config = config;
  bad_config.flags = UINT64_C(1);
  CHECK(uim_core_create(&bad_config, &allocator_a, &a) ==
        UIM_ERR_INVALID_ARGUMENT);
  bad_config = config;
  bad_config.reserved[0] = UINT64_C(1);
  CHECK(uim_core_create(&bad_config, &allocator_a, &a) ==
        UIM_ERR_INVALID_ARGUMENT);
  bad_config = config;
  bad_allocator.abi_version += 1U;
  CHECK(uim_core_create(&config, &bad_allocator, &a) ==
        UIM_ERR_ABI_MISMATCH);
  bad_allocator = allocator_a;
  bad_allocator.struct_size -= 1U;
  CHECK(uim_core_create(&config, &bad_allocator, &a) ==
        UIM_ERR_ABI_MISMATCH);
  bad_allocator = allocator_a;
  bad_allocator.allocate = NULL;
  CHECK(uim_core_create(&config, &bad_allocator, &a) ==
        UIM_ERR_INVALID_ARGUMENT);
  bad_allocator = allocator_a;
  bad_allocator.deallocate = NULL;
  CHECK(uim_core_create(&config, &bad_allocator, &a) ==
        UIM_ERR_INVALID_ARGUMENT);
  bad_allocator = allocator_a;
  bad_allocator.reserved[0] = UINT64_C(1);
  CHECK(uim_core_create(&config, &bad_allocator, &a) ==
        UIM_ERR_INVALID_ARGUMENT);
  CHECK(a == NULL && alloc_a.calls == 0U);

  alloc_fail.fail_on_call = 1U;
  status = uim_core_create(&config, &allocator_fail, &failed);
  CHECK(status == UIM_ERR_OUT_OF_MEMORY);
  CHECK(failed == NULL);
  CHECK(alloc_fail.calls == 1U && alloc_fail.frees == 0U);

  status = uim_core_create(&config, &allocator_budget, &budget_limited);
  CHECK(status == UIM_ERR_BUDGET_EXCEEDED);
  CHECK(budget_limited == NULL);
  CHECK(alloc_budget.calls == 0U);

  CHECK(uim_core_create(&config, &allocator_a, &a) == UIM_OK);
  CHECK(uim_core_create(&config, &allocator_b, &b) == UIM_OK);
  CHECK(uim_core_create(&config, &allocator_c, &c) == UIM_OK);
  CHECK(uim_core_create(&config, &allocator_d, &d) == UIM_OK);
  CHECK(a != b);
  CHECK(check_state(a, UIM_STATE_CREATED));
  CHECK(check_state(b, UIM_STATE_CREATED));
  CHECK(uim_core_start(a) == UIM_ERR_INVALID_STATE);
  CHECK(check_state(a, UIM_STATE_CREATED));
  CHECK(check_state(b, UIM_STATE_CREATED));
  CHECK(uim_core_destroy(&c) == UIM_OK); /* CREATED is safely destroyable. */
  CHECK(c == NULL);

  existing = a;
  CHECK(uim_core_create(&config, &allocator_a, &existing) ==
        UIM_ERR_OUTPUT_NOT_EMPTY);
  CHECK(existing == a);
  CHECK(check_state(a, UIM_STATE_CREATED));

  CHECK(uim_core_init(a) == UIM_OK);
  CHECK(uim_core_init(b) == UIM_OK);
  CHECK(check_state(a, UIM_STATE_READY));
  CHECK(check_state(b, UIM_STATE_READY));
  CHECK(uim_core_init(a) == UIM_ERR_INVALID_STATE);
  CHECK(check_state(a, UIM_STATE_READY));

  CHECK(uim_core_request_stop(a) == UIM_ERR_INVALID_STATE);
  CHECK(check_state(a, UIM_STATE_READY));
  CHECK(check_state(b, UIM_STATE_READY));
  CHECK(uim_core_init(d) == UIM_OK);
  CHECK(check_state(d, UIM_STATE_READY));
  CHECK(uim_core_destroy(&d) == UIM_OK); /* READY is safely destroyable. */
  CHECK(d == NULL);

  CHECK(uim_core_start(a) == UIM_OK);
  CHECK(uim_core_start(b) == UIM_OK);
  CHECK(check_state(a, UIM_STATE_RUNNING));
  CHECK(check_state(b, UIM_STATE_RUNNING));
  CHECK(uim_core_start(a) == UIM_ERR_INVALID_STATE);
  CHECK(check_state(a, UIM_STATE_RUNNING));
  CHECK(uim_core_destroy(&a) == UIM_ERR_INVALID_STATE);
  CHECK(a != NULL);
  CHECK(uim_core_request_stop(a) == UIM_OK);
  CHECK(check_state(a, UIM_STATE_STOPPED));
  CHECK(check_state(b, UIM_STATE_RUNNING));
  CHECK(uim_core_request_stop(a) == UIM_OK);
  CHECK(check_state(a, UIM_STATE_STOPPED));
  CHECK(uim_core_start(a) == UIM_ERR_INVALID_STATE);
  CHECK(check_state(a, UIM_STATE_STOPPED));
  CHECK(uim_core_destroy(&a) == UIM_OK);
  CHECK(a == NULL);
  CHECK(check_state(b, UIM_STATE_RUNNING));
  CHECK(uim_core_destroy(&b) == UIM_ERR_INVALID_STATE);
  CHECK(b != NULL);
  CHECK(uim_core_request_stop(b) == UIM_OK);
  CHECK(check_state(b, UIM_STATE_STOPPED));
  CHECK(uim_core_request_stop(b) == UIM_OK);
  CHECK(check_state(b, UIM_STATE_STOPPED));
  CHECK(uim_core_start(b) == UIM_ERR_INVALID_STATE);
  CHECK(check_state(b, UIM_STATE_STOPPED));
  CHECK(uim_core_destroy(&b) == UIM_OK);
  CHECK(b == NULL);
  CHECK(uim_core_destroy(&b) == UIM_OK);

  CHECK(alloc_a.calls == 1U && alloc_a.frees == 1U);
  CHECK(alloc_b.calls == 1U && alloc_b.frees == 1U);
  CHECK(alloc_c.calls == 1U && alloc_c.frees == 1U);
  CHECK(alloc_d.calls == 1U && alloc_d.frees == 1U);
  CHECK(alloc_a.record_count == 0U && alloc_b.record_count == 0U);
  CHECK(alloc_a.contract_error == 0 && alloc_b.contract_error == 0);
  CHECK(alloc_c.contract_error == 0 && alloc_d.contract_error == 0);
  CHECK(alloc_fail.contract_error == 0 && alloc_budget.contract_error == 0);

  /* N/A: no real init allocation exists, so init failure and FAILED-state
     recovery/destruction have no reachable failure source in this slice. */
  puts("PASS C1/C3/C4/C6 lifecycle isolation, failure outputs, state transitions, budget and allocator pairing");
  puts("N/A C2 init allocation failure: no CORE-001 init allocation exists");
  puts("N/A C5 FAILED cleanup/recreate: no reachable init failure source exists");
  puts("N/A C6 init-failure isolation: no CORE-001 init allocation exists");
  return 0;
}
