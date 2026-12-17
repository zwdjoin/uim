#include "uim/core_capability.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

typedef struct allocator_state { size_t live; } allocator_state_t;
static void *alloc_mem(void *ctx, size_t size, size_t alignment) {
  allocator_state_t *s = (allocator_state_t *)ctx;
  void *p;
  (void)alignment;
  p = malloc(size);
  if (p != NULL) ++s->live;
  return p;
}
static void free_mem(void *ctx, void *p, size_t size, size_t alignment) {
  allocator_state_t *s = (allocator_state_t *)ctx;
  (void)size; (void)alignment;
  if (p != NULL) { --s->live; free(p); }
}
static int setup(uim_core_t **core, uim_core_runtime_t **rt,
                 allocator_state_t *mem, uint64_t domain) {
  uim_core_config_v1_t cc = {0};
  uim_allocator_v1_t al = {0};
  uim_core_runtime_config_v1_t rc = {0};
  cc.struct_size = sizeof(cc); cc.abi_version = UIM_ABI_VERSION_1;
  al.struct_size = sizeof(al); al.abi_version = UIM_ABI_VERSION_1;
  al.context = mem; al.allocate = alloc_mem; al.deallocate = free_mem;
  al.instance_budget_bytes = UINT64_C(1) << 20;
  if (uim_core_create(&cc, &al, core) != UIM_OK ||
      uim_core_init(*core) != UIM_OK) return 0;
  rc.struct_size = sizeof(rc); rc.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  rc.event_capacity = 4U; rc.max_event_payload_bytes = 64U;
  rc.timer_capacity = 2U; rc.operation_capacity = 2U;
  rc.completion_capacity = 2U; rc.max_request_bytes = 8U;
  rc.max_result_bytes = 8U; rc.time_domain_id = domain; rc.epoch_id = 7U;
  return uim_core_runtime_open(*core, &rc, rt) == UIM_OK;
}
static int configure(uim_core_runtime_t *rt, size_t cap, uint64_t bytes) {
  uim_provider_registry_config_v1_t pc = {0};
  uim_provider_descriptor_v1_t pd = {0};
  uim_capability_registry_config_v1_t cc = {0};
  pc.struct_size = sizeof(pc); pc.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  pc.capacity = 1U;
  if (uim_core_runtime_provider_registry_configure(rt, &pc) != UIM_OK) return 0;
  pd.struct_size = sizeof(pd); pd.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  pd.logical_provider_id = 77U; pd.operation_kind_count = 1U;
  pd.operation_kinds[0] = 4U;
  if (uim_core_runtime_provider_register(rt, &pd) != UIM_OK) return 0;
  cc.struct_size = sizeof(cc); cc.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  cc.capacity = cap; cc.parameter_byte_budget = bytes;
  return uim_core_capability_registry_configure(rt, &cc) == UIM_OK;
}
static void descriptor(uim_capability_descriptor_v1_t *d, uint32_t kind) {
  memset(d, 0, sizeof(*d));
  d->struct_size = sizeof(*d); d->abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  d->capability_kind = kind; d->operation_kind_count = 1U;
  d->logical_provider_id = 77U; d->operation_kinds[0] = 4U;
  d->parameter_size = 3U;
  d->parameter_bytes[0] = 0x11U; d->parameter_bytes[1] = 0x22U;
  d->parameter_bytes[2] = 0x33U;
}
static int stop_runtime(uim_core_t *core, uim_core_runtime_t *rt) {
  return uim_core_runtime_quiesce(rt) == UIM_OK &&
         uim_core_request_stop(core) == UIM_OK;
}

int main(void) {
  uim_core_t *a = NULL, *b = NULL;
  uim_core_runtime_t *ra = NULL, *rb = NULL;
  allocator_state_t ma = {0}, mb = {0};
  uim_capability_descriptor_v1_t d, bad;
  uim_capability_id_v1_t a1 = {{0U, 0U}}, a2 = {{0U, 0U}}, a3 = {{0U, 0U}};
  uim_capability_id_v1_t b1 = {{0U, 0U}}, untouched = {{123U, 456U}};
  uim_capability_view_v1_t view = {0};
  uim_provider_descriptor_v1_t pd = {0};
  uim_provider_view_v1_t pv = {0};
  CHECK(setup(&a, &ra, &ma, 1U));
  CHECK(setup(&b, &rb, &mb, 1U));
  CHECK(configure(ra, 3U, 6U));
  CHECK(configure(rb, 1U, 6U));
  descriptor(&d, 9U);
  CHECK(uim_core_capability_create(ra, &d, &a1) == UIM_OK);
  CHECK(uim_core_capability_create(ra, &d, &a2) == UIM_OK);
  {
    uint64_t count = 0U;
    uim_capability_id_v1_t enumerated = {{0U, 0U}};
    uim_capability_view_v1_t listed = {0};
    listed.struct_size = sizeof(listed);
    listed.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
    CHECK(uim_core_capability_count(ra, &count) == UIM_OK && count == 2U);
    CHECK(uim_core_capability_at(ra, 0U, &enumerated, &listed) == UIM_OK);
    CHECK(enumerated.opaque[0] == a1.opaque[0] &&
          enumerated.opaque[1] == a1.opaque[1]);
    CHECK(listed.capability_kind == d.capability_kind &&
          listed.logical_provider_id == d.logical_provider_id);
    CHECK(uim_core_capability_at(ra, count, &enumerated, &listed) ==
          UIM_CAPABILITY_ERR_NOT_FOUND);
  }
  CHECK(a1.opaque[0] != 0U && a1.opaque[1] == 1U);
  CHECK(a2.opaque[0] == a1.opaque[0] && a2.opaque[1] == 2U);
  CHECK(uim_core_capability_create(rb, &d, &b1) == UIM_OK);
  CHECK(b1.opaque[0] != a1.opaque[0] && b1.opaque[1] == a1.opaque[1]);
  view.struct_size = sizeof(view); view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  CHECK(uim_core_capability_query(ra, &a1, &view) == UIM_OK);
  CHECK(view.capability_kind == 9U && view.logical_provider_id == 77U &&
        view.operation_kind_count == 1U && view.operation_kinds[0] == 4U &&
        view.parameter_size == 3U && view.parameter_bytes[2] == 0x33U);
  view.capability_kind = 0xabcdefU;
  CHECK(uim_core_capability_query(ra, &b1, &view) == UIM_CAPABILITY_ERR_NOT_FOUND &&
        view.capability_kind == 0xabcdefU);
  CHECK(uim_core_capability_query(ra, &untouched, &view) ==
        UIM_CAPABILITY_ERR_NOT_FOUND);
  bad = d; bad.parameter_size = UIM_CAPABILITY_MAX_PARAMETER_BYTES + 1U;
  CHECK(uim_core_capability_create(ra, &bad, &untouched) ==
        UIM_ERR_INVALID_ARGUMENT &&
        untouched.opaque[0] == 123U && untouched.opaque[1] == 456U);
  bad = d; bad.operation_kind_count = UIM_PROVIDER_REGISTRY_MAX_OPERATION_KINDS + 1U;
  CHECK(uim_core_capability_create(ra, &bad, &untouched) ==
        UIM_ERR_INVALID_ARGUMENT && untouched.opaque[0] == 123U);
  bad = d; bad.operation_kinds[1] = bad.operation_kinds[0];
  CHECK(uim_core_capability_create(ra, &bad, &untouched) ==
        UIM_ERR_INVALID_ARGUMENT && untouched.opaque[0] == 123U);
  bad = d; bad.parameter_size = 0U; bad.operation_kinds[0] = 5U;
  memset(bad.parameter_bytes, 0, sizeof(bad.parameter_bytes));
  CHECK(uim_core_capability_create(ra, &bad, &untouched) ==
        UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND && untouched.opaque[0] == 123U);
  bad = d; bad.parameter_size = 1U; bad.parameter_bytes[1] = 0x1U;
  CHECK(uim_core_capability_create(ra, &bad, &untouched) == UIM_ERR_INVALID_ARGUMENT);
  bad = d; bad.parameter_size = 1U;
  memset(bad.parameter_bytes + 1U, 0, sizeof(bad.parameter_bytes) - 1U);
  CHECK(uim_core_capability_create(ra, &bad, &untouched) == UIM_ERR_BUDGET_EXCEEDED &&
        untouched.opaque[0] == 123U && untouched.opaque[1] == 456U);
  descriptor(&d, 10U); d.parameter_size = 0U;
  memset(d.parameter_bytes, 0, sizeof(d.parameter_bytes));
  CHECK(uim_core_capability_create(ra, &d, &a3) == UIM_OK);
  descriptor(&d, 11U); d.parameter_size = 0U;
  memset(d.parameter_bytes, 0, sizeof(d.parameter_bytes));
  CHECK(uim_core_capability_create(ra, &d, &untouched) ==
        UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
  CHECK(uim_core_start(a) == UIM_OK && uim_core_start(b) == UIM_OK);
  descriptor(&d, 12U); d.parameter_size = 0U;
  memset(d.parameter_bytes, 0, sizeof(d.parameter_bytes));
  CHECK(uim_core_capability_create(ra, &d, &untouched) == UIM_ERR_INVALID_STATE);
  CHECK(uim_core_capability_release(ra, &a1) == UIM_ERR_INVALID_STATE);
  CHECK(stop_runtime(a, ra) && stop_runtime(b, rb));
  view.struct_size = sizeof(view); view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  CHECK(uim_core_capability_query(ra, &a1, &view) == UIM_OK);
  CHECK(uim_core_runtime_close(&ra) == UIM_ERR_BUSY && ra != NULL);
  pv.struct_size = sizeof(pv); pv.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  CHECK(uim_core_runtime_provider_query(ra, 77U, &pv) == UIM_OK);
  CHECK(uim_core_runtime_provider_unregister(ra, 77U) == UIM_ERR_BUSY);
  CHECK(uim_core_capability_release(ra, &a1) == UIM_OK);
  CHECK(uim_core_runtime_provider_unregister(ra, 77U) == UIM_ERR_BUSY);
  CHECK(uim_core_capability_release(ra, &a1) == UIM_CAPABILITY_ERR_NOT_FOUND);
  CHECK(uim_core_capability_release(ra, &a2) == UIM_OK);
  CHECK(uim_core_capability_release(ra, &a3) == UIM_OK);
  CHECK(uim_core_capability_query(ra, &a1, &view) == UIM_CAPABILITY_ERR_NOT_FOUND);
  CHECK(uim_core_runtime_provider_unregister(ra, 77U) == UIM_OK);
  CHECK(uim_core_runtime_provider_register(ra, &pd) == UIM_ERR_INVALID_STATE);
  CHECK(uim_core_runtime_provider_query(ra, 77U, &pv) ==
        UIM_PROVIDER_REGISTRY_ERR_NOT_FOUND);
  CHECK(uim_core_runtime_provider_registry_close(ra) == UIM_OK);
  CHECK(uim_core_runtime_close(&ra) == UIM_OK);
  CHECK(uim_core_destroy(&a) == UIM_OK && ma.live == 0U);

  CHECK(uim_core_capability_query(rb, &b1, &view) == UIM_OK);
  CHECK(uim_core_capability_release(rb, &b1) == UIM_OK);
  CHECK(uim_core_runtime_provider_unregister(rb, 77U) == UIM_OK);
  CHECK(uim_core_runtime_provider_registry_close(rb) == UIM_OK);
  CHECK(uim_core_runtime_close(&rb) == UIM_OK);
  CHECK(uim_core_destroy(&b) == UIM_OK && mb.live == 0U);
  puts("PASS Core-local Capability IDs, fixed budgets, binding and STOPPED teardown");
  return 0;
}
