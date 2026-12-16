#include "uim/core_provider_registry.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static void *alloc_mem(void *ctx, size_t size, size_t alignment) {
  (void)ctx; (void)alignment; return malloc(size);
}
static void free_mem(void *ctx, void *p, size_t size, size_t alignment) {
  (void)ctx; (void)size; (void)alignment; free(p);
}

int main(void) {
  uim_core_config_v1_t cc = {0};
  uim_core_runtime_config_v1_t rc = {0};
  uim_allocator_v1_t allocator = {0};
  uim_provider_registry_config_v1_t cfg = {0};
  uim_provider_descriptor_v1_t d = {0};
  uim_provider_view_v1_t v = {0};
  uim_provider_descriptor_v1_t replacement = {0};
  uim_operation_id_v1_t operation_id = {{0U, 0U}};
  uim_provider_request_v1_t request = {0};
  uim_periodic_source_config_v1_t source_config = {0};
  uim_periodic_source_id_v1_t source_id = {{0U, 0U}};
  uim_time_point_v1_t now = {0};
  uim_core_poll_result_v1_t poll = {0};
  uint64_t required = 0U;
  unsigned char request_bytes[8] = {0U};
  uim_core_t *core = NULL;
  uim_core_runtime_t *rt = NULL;
  cc.struct_size = sizeof(cc); cc.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = sizeof(allocator); allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.allocate = alloc_mem; allocator.deallocate = free_mem;
  allocator.instance_budget_bytes = UINT64_C(1) << 20;
  CHECK(uim_core_create(&cc, &allocator, &core) == UIM_OK);
  CHECK(uim_core_init(core) == UIM_OK);
  rc.struct_size = sizeof(rc); rc.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  rc.event_capacity = 4; rc.max_event_payload_bytes = 64; rc.timer_capacity = 2;
  rc.operation_capacity = 2; rc.completion_capacity = 2; rc.max_request_bytes = 8;
  rc.max_result_bytes = 8; rc.time_domain_id = 1; rc.epoch_id = 1;
  CHECK(uim_core_runtime_open(core, &rc, &rt) == UIM_OK);
  CHECK(uim_provider_registry_abi_version() == UIM_PROVIDER_REGISTRY_ABI_VERSION_1);
  cfg.struct_size = sizeof(cfg); cfg.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  cfg.capacity = 1;
  CHECK(uim_core_runtime_provider_registry_configure(rt, &cfg) == UIM_OK);
  d.struct_size = sizeof(d); d.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  d.logical_provider_id = 42; d.operation_kind_count = 8;
  for (uint32_t i = 0U; i < 8U; ++i) d.operation_kinds[i] = i + 1U;
  {
    uim_provider_descriptor_v1_t bad = d;
    bad.operation_kind_count = 9U;
    CHECK(uim_core_runtime_provider_register(rt, &bad) == UIM_ERR_INVALID_ARGUMENT);
    bad = d; bad.operation_kinds[1] = bad.operation_kinds[0];
    CHECK(uim_core_runtime_provider_register(rt, &bad) == UIM_ERR_INVALID_ARGUMENT);
    bad = d; bad.operation_kinds[7] = 0U;
    CHECK(uim_core_runtime_provider_register(rt, &bad) == UIM_ERR_INVALID_ARGUMENT);
    bad = d; bad.reserved[0] = 1U;
    CHECK(uim_core_runtime_provider_register(rt, &bad) == UIM_ERR_INVALID_ARGUMENT);
  }
  CHECK(uim_core_runtime_provider_register(rt, &d) == UIM_OK);
  CHECK(uim_core_runtime_provider_register(rt, &d) == UIM_PROVIDER_REGISTRY_ERR_DUPLICATE);
  {
    uim_provider_descriptor_v1_t second = d;
    second.logical_provider_id = 43U;
    CHECK(uim_core_runtime_provider_register(rt, &second) ==
          UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
  }
  v.struct_size = sizeof(v); v.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  CHECK(uim_core_runtime_provider_query(rt, 42, &v) == UIM_OK);
  CHECK(v.logical_provider_id == 42 && v.operation_kind_count == 8 &&
        v.operation_kinds[0] == 1 && v.operation_kinds[7] == 8);
  CHECK(uim_core_start(core) == UIM_OK);
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = 1U;
  now.epoch_id = 1U;
  poll.struct_size = sizeof(poll);
  poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  poll.next_wake.struct_size = sizeof(poll.next_wake);
  poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  CHECK(uim_core_runtime_poll(rt, &now, 1U, &poll) == UIM_OK);
  source_config.struct_size = sizeof(source_config);
  source_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  source_config.provider_id = 42U;
  source_config.operation_kind = 3U;
  source_config.period_ns = 10U;
  source_config.first_deadline.struct_size = sizeof(source_config.first_deadline);
  source_config.first_deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  source_config.first_deadline.time_domain_id = 1U;
  source_config.first_deadline.epoch_id = 1U;
  source_config.first_deadline.nanoseconds = 10U;
  CHECK(uim_core_runtime_periodic_source_start(rt, &source_config, &source_id) ==
        UIM_OK);
  CHECK(uim_core_runtime_provider_unregister(rt, 42U) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_periodic_source_stop(rt, &source_id) == UIM_OK);
  CHECK(uim_core_runtime_periodic_source_release(rt, &source_id) == UIM_OK);
  CHECK(uim_core_runtime_operation_submit(rt, 42, 99U, NULL, 0U,
                                          &operation_id) ==
        UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND);
  CHECK(uim_core_runtime_operation_submit(rt, 42, 3U, NULL, 0U,
                                          &operation_id) == UIM_OK);
  replacement = d; replacement.operation_kinds[0] = 9U;
  CHECK(uim_core_runtime_provider_replace(rt, 42, &replacement) == UIM_ERR_BUSY);
  request.struct_size = sizeof(request);
  request.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  CHECK(uim_core_runtime_provider_request_next(rt, &request, request_bytes,
                                               sizeof(request_bytes),
                                               &required) == UIM_OK);
  CHECK(request.provider_id == 42U && request.operation_kind == 3U);
  CHECK(uim_core_runtime_operation_mark_unknown(rt, &operation_id,
      UIM_OPERATION_UNKNOWN_REASON_HOST) == UIM_OK);
  CHECK(uim_core_runtime_provider_replace(rt, 42, &replacement) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_provider_unregister(rt, 42) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_provider_respond(rt, &operation_id,
      UIM_PROVIDER_OUTCOME_SUCCESS, 0U, NULL, 0U) == UIM_OK);
  CHECK(uim_core_runtime_provider_replace(rt, 42, &replacement) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_provider_unregister(rt, 42) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_completion_consume(rt, &operation_id, NULL, 0U,
                                             &required) == UIM_OK);
  CHECK(uim_core_runtime_provider_replace(rt, 42, &replacement) == UIM_OK);
  v.struct_size = sizeof(v); v.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  CHECK(uim_core_runtime_provider_query(rt, 42, &v) == UIM_OK &&
        v.operation_kinds[0] == 9U && v.logical_provider_id == 42U);
  CHECK(uim_core_runtime_quiesce(rt) == UIM_OK);
  CHECK(uim_core_request_stop(core) == UIM_OK);
  v.struct_size = sizeof(v); v.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  CHECK(uim_core_runtime_provider_query(rt, 42, &v) == UIM_OK &&
        v.logical_provider_id == 42U);
  CHECK(uim_core_runtime_provider_register(rt, &d) == UIM_ERR_INVALID_STATE);
  CHECK(uim_core_runtime_provider_replace(rt, 42, &replacement) ==
        UIM_ERR_INVALID_STATE);
  CHECK(uim_core_runtime_provider_unregister(rt, 42) == UIM_OK);
  CHECK(uim_core_runtime_provider_query(rt, 42, &v) == UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND);
  CHECK(uim_core_runtime_close(&rt) == UIM_ERR_BUSY && rt != NULL);
  CHECK(uim_core_runtime_provider_registry_close(rt) == UIM_OK);
  CHECK(uim_core_runtime_close(&rt) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  puts("PASS bounded Provider Registry ABI and lifecycle");
  return 0;
}
