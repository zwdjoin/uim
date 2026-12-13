#include "uim/core_runtime.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *allocate(void *ctx, size_t size, size_t alignment) {
  (void)ctx;
  (void)alignment;
  return malloc(size);
}
static void deallocate(void *ctx, void *ptr, size_t size, size_t alignment) {
  (void)ctx;
  (void)size;
  (void)alignment;
  free(ptr);
}

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x);              \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static void init_poll(uim_core_poll_result_v1_t *p) {
  memset(p, 0, sizeof(*p));
  p->struct_size = sizeof(*p);
  p->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  p->next_wake.struct_size = sizeof(p->next_wake);
  p->next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
}
static void init_now(uim_time_point_v1_t *n, uint64_t ns) {
  memset(n, 0, sizeof(*n));
  n->struct_size = sizeof(*n);
  n->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  n->time_domain_id = 77;
  n->epoch_id = 3;
  n->nanoseconds = ns;
}
static void init_request(uim_provider_request_v1_t *r) {
  memset(r, 0, sizeof(*r));
  r->struct_size = sizeof(*r);
  r->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
}
static void init_completion(uim_completion_view_v1_t *c) {
  memset(c, 0, sizeof(*c));
  c->struct_size = sizeof(*c);
  c->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
}
static void init_source_view(uim_periodic_source_view_v1_t *v) {
  memset(v, 0, sizeof(*v));
  v->struct_size = sizeof(*v);
  v->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
}

int main(void) {
  uim_core_t *core = NULL;
  uim_core_runtime_t *rt = NULL;
  uim_core_config_v1_t cc = {0};
  uim_allocator_v1_t allocator = {0};
  uim_core_runtime_config_v1_t rc = {0};
  uim_time_point_v1_t now;
  uim_core_poll_result_v1_t poll;
  uim_periodic_source_config_v1_t cfg = {0};
  uim_periodic_source_id_v1_t source = {{0, 0}}, stopped = {{0, 0}},
                              backlog = {{0, 0}}, extra = {{11, 22}};
  uim_periodic_source_view_v1_t view;
  uim_provider_request_v1_t request;
  uim_completion_view_v1_t completion;
  uim_operation_id_v1_t operation;
  uim_provider_cancel_v1_t cancel;
  char bytes[8] = {0};
  uint64_t required = 0;
  uint64_t cancelled = 0;
  cc.struct_size = sizeof(cc);
  cc.abi_version = UIM_ABI_VERSION_1;
  allocator.struct_size = sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.allocate = allocate;
  allocator.deallocate = deallocate;
  allocator.instance_budget_bytes = UINT64_C(1) << 24;
  CHECK(uim_core_create(&cc, &allocator, &core) == UIM_OK);
  CHECK(uim_core_init(core) == UIM_OK);
  rc.struct_size = sizeof(rc);
  rc.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  rc.event_capacity = 4;
  rc.max_event_payload_bytes = 64;
  rc.timer_capacity = 2;
  rc.operation_capacity = 1;
  rc.completion_capacity = 2;
  rc.max_request_bytes = sizeof(bytes);
  rc.max_result_bytes = sizeof(bytes);
  rc.time_domain_id = 77;
  rc.epoch_id = 3;
  CHECK(uim_core_runtime_open(core, &rc, &rt) == UIM_OK);
  CHECK(uim_core_start(core) == UIM_OK);
  init_now(&now, 10);
  init_poll(&poll);
  {
    uim_status_t ps = uim_core_runtime_poll(rt, &now, 4, &poll);
    if (ps != UIM_OK)
      fprintf(stderr, "poll deadline status %d flags %u\n", ps, poll.flags);
    CHECK(ps == UIM_OK);
  }

  cfg.struct_size = sizeof(cfg);
  cfg.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  cfg.provider_id = 900;
  cfg.operation_kind = 4;
  cfg.period_ns = 5;
  cfg.first_deadline.struct_size = sizeof(cfg.first_deadline);
  cfg.first_deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  cfg.first_deadline.time_domain_id = 77;
  cfg.first_deadline.epoch_id = 3;
  cfg.first_deadline.nanoseconds = 15;
  cfg.template_bytes = "sample";
  cfg.template_size = 6;
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &source) == UIM_OK);
  init_source_view(&view);
  view.struct_size--;
  CHECK(uim_core_runtime_periodic_source_status(rt, &source, &view) ==
        UIM_ERR_ABI_MISMATCH);
  CHECK(view.state == 0U);
  cfg.first_deadline.time_domain_id++;
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &stopped) ==
        UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH);
  cfg.first_deadline.time_domain_id--;
  init_now(&now, 14);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 4, &poll) == UIM_OK);
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(rt, &request, bytes,
                                               sizeof(bytes), &required) ==
        UIM_CORE_RUNTIME_ERR_EMPTY);
  init_now(&now, 15);
  init_poll(&poll);
  {
    uim_status_t ps = uim_core_runtime_poll(rt, &now, 4, &poll);
    if (ps != UIM_OK)
      fprintf(stderr, "deadline poll status %d flags %u\n", ps, poll.flags);
    CHECK(ps == UIM_OK);
  }
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(
            rt, &request, bytes, sizeof(bytes), &required) == UIM_OK);
  CHECK(request.provider_id == 900 && request.operation_kind == 4 &&
        request.request_size == 6 && memcmp(bytes, "sample", 6) == 0);
  operation = request.operation_id;
  CHECK(uim_core_runtime_provider_respond(rt, &operation,
                                          UIM_PROVIDER_OUTCOME_SUCCESS, 0,
                                          "19.5", 4) == UIM_OK);
  init_completion(&completion);
  CHECK(uim_core_runtime_completion_peek(rt, &completion) == UIM_OK);
  CHECK(uim_core_runtime_completion_consume(
            rt, &operation, bytes, sizeof(bytes), &required) == UIM_OK);
  CHECK(required == 4 && memcmp(bytes, "19.5", 4) == 0);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &source, &view) == UIM_OK);
  CHECK(view.state == UIM_PERIODIC_SOURCE_STATE_ARMED &&
        view.source_sequence == 1 && view.next_deadline_ns == 20);

  init_now(&now, 20);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 4, &poll) == UIM_OK);
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(
            rt, &request, bytes, sizeof(bytes), &required) == UIM_OK);
  operation = request.operation_id;
  CHECK(uim_core_runtime_provider_respond(rt, &operation,
                                          UIM_PROVIDER_OUTCOME_FAILURE, 5, NULL,
                                          0) == UIM_OK);
  init_completion(&completion);
  CHECK(uim_core_runtime_completion_peek(rt, &completion) == UIM_OK);
  CHECK(completion.terminal_state == UIM_OPERATION_STATE_FAILED);
  CHECK(uim_core_runtime_completion_consume(rt, &operation, NULL, 0,
                                            &required) == UIM_OK);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &source, &view) == UIM_OK);
  CHECK(view.state == UIM_PERIODIC_SOURCE_STATE_FAILED &&
        view.reason == UIM_PERIODIC_SOURCE_REASON_PROVIDER_FAILURE &&
        view.source_sequence == 2);
  CHECK(uim_core_runtime_periodic_source_release(rt, &source) == UIM_OK);

  /* A full Operation slot retains the next due trigger without losing it. */
  cfg.first_deadline.nanoseconds = 25;
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &stopped) == UIM_OK);
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &backlog) == UIM_OK);
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &extra) ==
        UIM_CORE_RUNTIME_ERR_EXHAUSTED);
  CHECK(extra.opaque[0] == 11 && extra.opaque[1] == 22);
  init_now(&now, 25);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 1, &poll) == UIM_OK);
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(
            rt, &request, bytes, sizeof(bytes), &required) == UIM_OK);
  operation = request.operation_id;
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 1, &poll) == UIM_OK);
  CHECK((poll.flags & UIM_CORE_POLL_IMMEDIATE_WORK) == 0U);
  CHECK(uim_core_runtime_provider_respond(rt, &operation,
                                          UIM_PROVIDER_OUTCOME_SUCCESS, 0, "ok",
                                          2) == UIM_OK);
  init_completion(&completion);
  CHECK(uim_core_runtime_completion_peek(rt, &completion) == UIM_OK);
  CHECK(uim_core_runtime_completion_consume(
            rt, &operation, bytes, sizeof(bytes), &required) == UIM_OK);
  init_now(&now, 25);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 1, &poll) == UIM_OK);
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(
            rt, &request, bytes, sizeof(bytes), &required) == UIM_OK);
  operation = request.operation_id;
  /* Stop the first source while armed, then test a running cancellation. */
  CHECK(uim_core_runtime_periodic_source_stop(rt, &stopped) == UIM_OK);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &stopped, &view) ==
            UIM_OK &&
        view.state == UIM_PERIODIC_SOURCE_STATE_STOPPED);
  CHECK(uim_core_runtime_periodic_source_release(rt, &stopped) == UIM_OK);
  CHECK(uim_core_runtime_periodic_source_stop(rt, &backlog) == UIM_OK);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &backlog, &view) ==
            UIM_OK &&
        view.state == UIM_PERIODIC_SOURCE_STATE_STOPPING);
  memset(&cancel, 0, sizeof(cancel));
  cancel.struct_size = sizeof(cancel);
  cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  CHECK(uim_core_runtime_provider_cancel_next(rt, &cancel) == UIM_OK);
  CHECK(uim_core_runtime_operation_mark_unknown(
            rt, &operation, UIM_OPERATION_UNKNOWN_REASON_HOST) == UIM_OK);
  CHECK(uim_core_runtime_periodic_source_release(rt, &backlog) == UIM_ERR_BUSY);
  CHECK(uim_core_runtime_provider_respond(rt, &operation,
                                          UIM_PROVIDER_OUTCOME_CANCELLED, 0,
                                          NULL, 0) == UIM_OK);
  init_completion(&completion);
  CHECK(uim_core_runtime_completion_peek(rt, &completion) == UIM_OK);
  CHECK(uim_core_runtime_completion_consume(rt, &operation, NULL, 0,
                                            &required) == UIM_OK);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &backlog, &view) ==
            UIM_OK &&
        view.state == UIM_PERIODIC_SOURCE_STATE_STOPPED);
  CHECK(uim_core_runtime_periodic_source_release(rt, &backlog) == UIM_OK);

  /* A successful sample near uint64 max is consumed, then cadence exhausts. */
  cfg.first_deadline.nanoseconds = UINT64_MAX - 1U;
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &source) == UIM_OK);
  init_now(&now, UINT64_MAX - 1U);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 2, &poll) == UIM_OK);
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(
            rt, &request, bytes, sizeof(bytes), &required) == UIM_OK);
  operation = request.operation_id;
  CHECK(uim_core_runtime_provider_respond(rt, &operation,
                                          UIM_PROVIDER_OUTCOME_SUCCESS, 0, "ok",
                                          2) == UIM_OK);
  init_completion(&completion);
  CHECK(uim_core_runtime_completion_peek(rt, &completion) == UIM_OK);
  CHECK(uim_core_runtime_completion_consume(
            rt, &operation, bytes, sizeof(bytes), &required) == UIM_OK);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &source, &view) == UIM_OK &&
        view.state == UIM_PERIODIC_SOURCE_STATE_EXHAUSTED &&
        view.reason == UIM_PERIODIC_SOURCE_REASON_TIME_OVERFLOW);
  CHECK(uim_core_runtime_periodic_source_release(rt, &source) == UIM_OK);

  /* Quiesce prevents a due trigger from creating new Provider work. */
  cfg.first_deadline.nanoseconds = UINT64_MAX;
  CHECK(uim_core_runtime_periodic_source_start(rt, &cfg, &stopped) == UIM_OK);
  CHECK(uim_core_runtime_quiesce(rt) == UIM_OK);
  init_now(&now, UINT64_MAX);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 2, &poll) == UIM_OK);
  init_request(&request);
  CHECK(uim_core_runtime_provider_request_next(rt, &request, bytes,
                                               sizeof(bytes), &required) ==
        UIM_CORE_RUNTIME_ERR_EMPTY);
  CHECK(uim_core_runtime_periodic_source_stop(rt, &stopped) == UIM_OK);
  init_poll(&poll);
  CHECK(uim_core_runtime_poll(rt, &now, 2, &poll) == UIM_OK);
  init_source_view(&view);
  CHECK(uim_core_runtime_periodic_source_status(rt, &stopped, &view) ==
            UIM_OK &&
        view.state == UIM_PERIODIC_SOURCE_STATE_STOPPED);
  CHECK(uim_core_runtime_periodic_source_release(rt, &stopped) == UIM_OK);

  CHECK(uim_core_runtime_cancel_timers(rt, &cancelled) == UIM_OK);
  CHECK(uim_core_request_stop(core) == UIM_OK);
  CHECK(uim_core_runtime_close(&rt) == UIM_OK);
  CHECK(uim_core_destroy(&core) == UIM_OK);
  puts(
      "PASS periodic Provider source cadence, failure, stop and UNKNOWN drain");
  return 0;
}
