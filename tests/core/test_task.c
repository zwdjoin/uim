#include "uim/core_task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

typedef struct allocator_state { size_t live; } allocator_state_t;
static void *alloc_mem(void *ctx, size_t size, size_t alignment) {
  allocator_state_t *s = (allocator_state_t *)ctx;
  void *p; (void)alignment; p = malloc(size); if (p != NULL) ++s->live; return p;
}
static void free_mem(void *ctx, void *p, size_t size, size_t alignment) {
  allocator_state_t *s = (allocator_state_t *)ctx;
  (void)size; (void)alignment; if (p != NULL) { --s->live; free(p); }
}

static int setup(uim_core_t **core, uim_core_runtime_t **runtime,
                 allocator_state_t *memory) {
  uim_core_config_v1_t cc = {0};
  uim_allocator_v1_t allocator = {0};
  uim_core_runtime_config_v1_t rc = {0};
  uim_provider_registry_config_v1_t pc = {0};
  uim_provider_descriptor_v1_t pd = {0};
  uim_capability_registry_config_v1_t ccfg = {0};
  uim_capability_descriptor_v1_t cd = {0};
  uim_task_manager_config_v1_t tc = {0};
  uim_capability_id_v1_t capability;
  cc.struct_size = sizeof(cc); cc.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = sizeof(allocator); allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = memory; allocator.allocate = alloc_mem;
  allocator.deallocate = free_mem; allocator.instance_budget_bytes = UINT64_C(1) << 20;
  if (uim_core_create(&cc, &allocator, core) != UIM_OK ||
      uim_core_init(*core) != UIM_OK) return 0;
  rc.struct_size = sizeof(rc); rc.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  rc.event_capacity = 8U; rc.max_event_payload_bytes = 96U;
  rc.timer_capacity = 4U; rc.operation_capacity = 4U; rc.completion_capacity = 4U;
  rc.max_request_bytes = 64U; rc.max_result_bytes = 64U;
  rc.time_domain_id = 41U; rc.epoch_id = 9U;
  if (uim_core_runtime_open(*core, &rc, runtime) != UIM_OK) return 0;
  pc.struct_size = sizeof(pc); pc.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  pc.capacity = 1U;
  if (uim_core_runtime_provider_registry_configure(*runtime, &pc) != UIM_OK) return 0;
  pd.struct_size = sizeof(pd); pd.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  pd.logical_provider_id = 77U; pd.operation_kind_count = 1U;
  pd.operation_kinds[0] = 4U;
  if (uim_core_runtime_provider_register(*runtime, &pd) != UIM_OK) return 0;
  ccfg.struct_size = sizeof(ccfg); ccfg.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  ccfg.capacity = 2U; ccfg.parameter_byte_budget = 32U;
  if (uim_core_capability_registry_configure(*runtime, &ccfg) != UIM_OK) return 0;
  cd.struct_size = sizeof(cd); cd.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
  cd.capability_kind = 12U; cd.operation_kind_count = 1U;
  cd.logical_provider_id = 77U; cd.operation_kinds[0] = 4U;
  if (uim_core_capability_create(*runtime, &cd, &capability) != UIM_OK) return 0;
  tc.struct_size = sizeof(tc); tc.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  tc.capacity = 2U; tc.max_description_bytes = 32U;
  return uim_core_runtime_task_manager_configure(*runtime, &tc) == UIM_OK;
}

static void init_view(uim_task_view_v1_t *view) {
  memset(view, 0, sizeof(*view)); view->struct_size = sizeof(*view);
  view->abi_version = UIM_CORE_TASK_ABI_VERSION_1;
}

static int request_next(uim_core_runtime_t *runtime,
                        uim_provider_request_v1_t *request,
                        unsigned char *payload, uint64_t *required) {
  memset(request, 0, sizeof(*request));
  request->struct_size = sizeof(*request);
  request->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  return uim_core_runtime_provider_request_next(runtime, request, payload, 64U,
                                                 required) == UIM_OK;
}

static int poll_at(uim_core_runtime_t *runtime, uint64_t now_ns) {
  uim_time_point_v1_t now = {0};
  uim_core_poll_result_v1_t result = {0};
  now.struct_size = sizeof(now); now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = 41U; now.epoch_id = 9U; now.nanoseconds = now_ns;
  result.struct_size = sizeof(result);
  result.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  result.next_wake.struct_size = sizeof(result.next_wake);
  result.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  return uim_core_runtime_poll(runtime, &now, 8U, &result) == UIM_OK;
}

static void set_deadline(uim_task_descriptor_v1_t *descriptor,
                         uint64_t nanoseconds) {
  descriptor->flags = UIM_CORE_TASK_FLAG_DEADLINE_VALID;
  descriptor->deadline.struct_size = sizeof(descriptor->deadline);
  descriptor->deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  descriptor->deadline.time_domain_id = 41U;
  descriptor->deadline.epoch_id = 9U;
  descriptor->deadline.nanoseconds = nanoseconds;
}

int main(void) {
  uim_core_t *core = NULL;
  uim_core_runtime_t *runtime = NULL;
  allocator_state_t memory = {0};
  uim_task_descriptor_v1_t descriptor = {0};
  uim_task_id_v1_t first = {{0U, 0U}}, second = {{0U, 0U}}, foreign;
  uim_task_view_v1_t view;
  unsigned char input[] = {0x11U, 0x22U, 0x33U};
  unsigned char output[8] = {0U}, request_payload[64] = {0U};
  uint64_t required = 0U;
  CHECK(setup(&core, &runtime, &memory));
  CHECK(uim_core_start(core) == UIM_OK);
  descriptor.struct_size = sizeof(descriptor);
  descriptor.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  descriptor.task_kind = 5U; descriptor.required_capability_kind = 12U;
  descriptor.operation_kind = 4U; descriptor.description_size = sizeof(input);
  descriptor.description = input;
  {
    uim_task_descriptor_v1_t wrong_domain = descriptor;
    uim_task_id_v1_t untouched = {{91U, 92U}};
    set_deadline(&wrong_domain, 5U);
    wrong_domain.deadline.time_domain_id++;
    CHECK(uim_core_task_submit(runtime, &wrong_domain, &untouched) ==
          UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH);
    CHECK(untouched.opaque[0] == 91U && untouched.opaque[1] == 92U);
  }
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK);
  CHECK(first.opaque[0] != 0U && first.opaque[1] == 1U);
  memset(input, 0xee, sizeof(input));
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK);
  CHECK(view.state == UIM_CORE_TASK_STATE_QUEUED && view.task_kind == 5U &&
        view.required_capability_kind == 12U && view.operation_kind == 4U &&
        view.description_size == 3U && view.capability_id.opaque[0] == 0U &&
        view.operation_id.opaque[0] == 0U && view.state_version == 1U);
  CHECK(uim_core_task_description_read(runtime, &first, output, 2U, &required) ==
        UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL && required == 3U);
  CHECK(uim_core_task_description_read(runtime, &first, output, sizeof(output),
                                        &required) == UIM_OK && required == 3U);
  CHECK(output[0] == 0x11U && output[1] == 0x22U && output[2] == 0x33U);
  {
    uim_task_descriptor_v1_t too_large = descriptor;
    uim_task_id_v1_t untouched = {{81U, 82U}};
    too_large.description_size = 33U;
    CHECK(uim_core_task_submit(runtime, &too_large, &untouched) ==
          UIM_ERR_INVALID_ARGUMENT);
    CHECK(untouched.opaque[0] == 81U && untouched.opaque[1] == 82U);
  }
  foreign = first; foreign.opaque[0]++;
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &foreign, &view) == UIM_CORE_TASK_ERR_NOT_FOUND);
  descriptor.description_size = 0U; descriptor.description = NULL;
  descriptor.required_capability_kind = 99U;
  CHECK(uim_core_task_submit(runtime, &descriptor, &second) == UIM_OK);
  CHECK(uim_core_task_submit(runtime, &descriptor, &foreign) ==
        UIM_CORE_RUNTIME_ERR_QUEUE_FULL);
  CHECK(uim_core_task_dispatch_local(runtime, &second) ==
        UIM_CAPABILITY_ERR_NOT_FOUND);
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &second, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_QUEUED);
  CHECK(uim_core_task_cancel(runtime, &second) == UIM_OK);
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &second, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_CANCELLED);
  CHECK(uim_core_task_release(runtime, &second) == UIM_OK);
  descriptor.required_capability_kind = 12U;
  CHECK(uim_core_task_dispatch_local(runtime, &first) == UIM_OK);
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_SUBMITTED &&
        view.capability_id.opaque[0] != 0U && view.operation_id.opaque[0] != 0U &&
        view.id.opaque[0] != view.capability_id.opaque[0] &&
        view.id.opaque[0] != view.operation_id.opaque[0] &&
        view.state_version == 2U);
  {
    uim_provider_request_v1_t request;
    CHECK(request_next(runtime, &request, request_payload, &required));
    CHECK(request.provider_id == 77U && request.operation_kind == 4U &&
          request.request_size == 3U && request_payload[0] == 0x11U &&
          request.operation_id.opaque[0] == view.operation_id.opaque[0] &&
          request.operation_id.opaque[1] == view.operation_id.opaque[1]);
  }
  CHECK(uim_core_task_release(runtime, &first) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_operation_mark_unknown(runtime, &view.operation_id,
      UIM_OPERATION_UNKNOWN_REASON_HOST) == UIM_OK);
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN &&
        view.state_version == 3U);
  CHECK(uim_core_task_release(runtime, &first) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_provider_respond(runtime, &view.operation_id,
      UIM_PROVIDER_OUTCOME_SUCCESS, 0U, "ok", 2U) == UIM_OK);
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_SUCCEEDED);
  CHECK(uim_core_task_result_consume(runtime, &first, output, 1U, &required) ==
        UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL && required == 2U);
  CHECK(uim_core_task_result_consume(runtime, &first, output, sizeof(output),
                                     &required) == UIM_OK && required == 2U);
  CHECK(output[0] == 'o' && output[1] == 'k');
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_CORE_TASK_ERR_NOT_FOUND);

  /* A deterministic Provider failure remains FAILED, distinct from UNKNOWN. */
  descriptor.description_size = 0U; descriptor.description = NULL;
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
        first.opaque[1] == 3U);
  CHECK(uim_core_task_dispatch_local(runtime, &first) == UIM_OK);
  {
    uim_provider_request_v1_t request;
    CHECK(request_next(runtime, &request, request_payload, &required));
    CHECK(uim_core_runtime_provider_respond(runtime, &request.operation_id,
        UIM_PROVIDER_OUTCOME_FAILURE, 23U, NULL, 0U) == UIM_OK);
  }
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_FAILED);
  CHECK(uim_core_task_result_consume(runtime, &first, NULL, 0U, &required) ==
        UIM_OK && required == 0U);
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);

  /* A queued task expires on the configured Runtime clock. */
  descriptor.flags = 0U;
  memset(&descriptor.deadline, 0, sizeof(descriptor.deadline));
  set_deadline(&descriptor, 10U);
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
        first.opaque[1] == 4U);
  CHECK(poll_at(runtime, 10U));
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_EXPIRED);
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);

  /* A not-yet-delivered operation expires deterministically and still keeps
     its reserved Completion until the caller consumes it. */
  set_deadline(&descriptor, 20U);
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
        first.opaque[1] == 5U);
  CHECK(uim_core_task_dispatch_local(runtime, &first) == UIM_OK);
  CHECK(poll_at(runtime, 20U));
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_EXPIRED);
  CHECK(uim_core_task_release(runtime, &first) == UIM_ERR_BUSY);
  CHECK(uim_core_task_result_consume(runtime, &first, NULL, 0U, &required) ==
        UIM_OK && required == 0U);
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);

  /* An already running task becomes UNKNOWN at deadline; no retry is implied. */
  set_deadline(&descriptor, 30U);
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
        first.opaque[1] == 6U);
  CHECK(uim_core_task_dispatch_local(runtime, &first) == UIM_OK);
  {
    uim_provider_request_v1_t request;
    CHECK(request_next(runtime, &request, request_payload, &required));
    CHECK(poll_at(runtime, 30U));
    init_view(&view);
    CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
          view.state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN);
    CHECK(uim_core_task_release(runtime, &first) == UIM_ERR_BUSY);
    CHECK(uim_core_runtime_provider_respond(runtime, &request.operation_id,
        UIM_PROVIDER_OUTCOME_SUCCESS, 0U, "late", 4U) == UIM_OK);
  }
  CHECK(uim_core_task_result_consume(runtime, &first, output, sizeof(output),
                                      &required) == UIM_OK && required == 4U);
  CHECK(memcmp(output, "late", 4U) == 0);
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);

  /* Running cancellation remains pending until the Provider confirms it. */
  descriptor.flags = 0U;
  memset(&descriptor.deadline, 0, sizeof(descriptor.deadline));
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
        first.opaque[1] == 7U);
  CHECK(uim_core_task_dispatch_local(runtime, &first) == UIM_OK);
  {
    uim_provider_request_v1_t request;
    uim_provider_cancel_v1_t cancel;
    CHECK(request_next(runtime, &request, request_payload, &required));
    CHECK(uim_core_task_cancel(runtime, &first) == UIM_OK);
    init_view(&view);
    CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
          view.state == UIM_CORE_TASK_STATE_CANCEL_REQUESTED);
    memset(&cancel, 0, sizeof(cancel));
    cancel.struct_size = sizeof(cancel);
    cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    CHECK(uim_core_runtime_provider_cancel_next(runtime, &cancel) == UIM_OK &&
          cancel.operation_id.opaque[1] == request.operation_id.opaque[1]);
    CHECK(uim_core_runtime_provider_respond(runtime, &request.operation_id,
        UIM_PROVIDER_OUTCOME_CANCELLED, 0U, NULL, 0U) == UIM_OK);
  }
  init_view(&view);
  CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
        view.state == UIM_CORE_TASK_STATE_CANCELLED);
  CHECK(uim_core_task_result_consume(runtime, &first, NULL, 0U, &required) ==
        UIM_OK && required == 0U);
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);

  /* Source and Task deadlines share the ordered Timer/Event Queue. A single
     Poll must capture the interleaved internal event types without loss. */
  {
    uim_periodic_source_config_v1_t source_config = {0};
    uim_periodic_source_id_v1_t source_id = {{0U, 0U}};
    uim_completion_view_v1_t completion = {0};
    uim_operation_id_v1_t operation_id;
    source_config.struct_size = sizeof(source_config);
    source_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.provider_id = 77U;
    source_config.operation_kind = 4U;
    source_config.period_ns = 10U;
    source_config.first_deadline.struct_size = sizeof(source_config.first_deadline);
    source_config.first_deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.first_deadline.time_domain_id = 41U;
    source_config.first_deadline.epoch_id = 9U;
    source_config.first_deadline.nanoseconds = 40U;
    CHECK(uim_core_runtime_periodic_source_start(runtime, &source_config,
                                                 &source_id) == UIM_OK);
    set_deadline(&descriptor, 40U);
    CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
          first.opaque[1] == 8U);
    CHECK(poll_at(runtime, 40U));
    init_view(&view);
    CHECK(uim_core_task_query(runtime, &first, &view) == UIM_OK &&
          view.state == UIM_CORE_TASK_STATE_EXPIRED);
    CHECK(uim_core_task_release(runtime, &first) == UIM_OK);
    {
      uim_provider_request_v1_t request;
      CHECK(request_next(runtime, &request, request_payload, &required));
      operation_id = request.operation_id;
    }
    CHECK(uim_core_runtime_provider_respond(runtime, &operation_id,
        UIM_PROVIDER_OUTCOME_SUCCESS, 0U, NULL, 0U) == UIM_OK);
    completion.struct_size = sizeof(completion);
    completion.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    CHECK(uim_core_runtime_completion_peek(runtime, &completion) == UIM_OK &&
          completion.id.opaque[0] == operation_id.opaque[0] &&
          completion.id.opaque[1] == operation_id.opaque[1]);
    CHECK(uim_core_runtime_completion_consume(runtime, &operation_id, NULL, 0U,
                                               &required) == UIM_OK);
    CHECK(uim_core_runtime_periodic_source_stop(runtime, &source_id) == UIM_OK);
    CHECK(uim_core_runtime_periodic_source_release(runtime, &source_id) == UIM_OK);
  }
  /* Bulk timer cancellation must clear task timer ownership so an unexpired
     queued task can be released and the runtime can close safely. */
  set_deadline(&descriptor, 1000U);
  CHECK(uim_core_task_submit(runtime, &descriptor, &first) == UIM_OK &&
        first.opaque[1] == 9U);
  CHECK(uim_core_runtime_quiesce(runtime) == UIM_OK);
  {
    uint64_t cancelled = 0U;
    CHECK(uim_core_runtime_cancel_timers(runtime, &cancelled) == UIM_OK &&
          cancelled == 1U);
  }
  CHECK(uim_core_task_release(runtime, &first) == UIM_OK);
  CHECK(uim_core_request_stop(core) == UIM_OK);
  {
    uim_capability_id_v1_t cap = {{0U, 0U}};
    uim_capability_view_v1_t cap_view = {0};
    uim_provider_view_v1_t provider = {0};
    uint64_t count = 0U;
    cap_view.struct_size = sizeof(cap_view);
    cap_view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
    CHECK(uim_core_capability_count(runtime, &count) == UIM_OK && count == 1U);
    CHECK(uim_core_capability_at(runtime, 0U, &cap, &cap_view) == UIM_OK);
    CHECK(uim_core_capability_release(runtime, &cap) == UIM_OK);
    CHECK(uim_core_runtime_provider_unregister(runtime, 77U) == UIM_OK);
    CHECK(uim_core_runtime_provider_registry_close(runtime) == UIM_OK);
    (void)provider;
  }
  CHECK(uim_core_runtime_close(&runtime) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK && memory.live == 0U);
  puts("PASS bounded Core task lifecycle, distinct IDs, Capability dispatch, UNKNOWN and result ownership");
  return 0;
}
