#include "uim/core_runtime.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x);              \
      return 1;                                                                \
    }                                                                          \
  } while (0)
typedef struct allocator_state {
  size_t calls, live;
  size_t fail_on;
} allocator_state_t;
static void *allocate(void *ctx, size_t n, size_t a) {
  allocator_state_t *s = ctx;
  (void)a;
  ++s->calls;
  if (s->fail_on == s->calls)
    return NULL;
  {
    void *p = malloc(n);
    if (p != NULL)
      ++s->live;
    return p;
  }
}
static void deallocate(void *ctx, void *p, size_t n, size_t a) {
  allocator_state_t *s = ctx;
  (void)n;
  (void)a;
  if (p != NULL) {
    --s->live;
    free(p);
  }
}
static int setup(uim_core_t **core, uim_core_runtime_t **rt, uint64_t domain,
                 allocator_state_t *mem, uint64_t budget) {
  uim_core_config_v1_t cc = {0};
  uim_allocator_v1_t al = {0};
  uim_core_runtime_config_v1_t rc = {0};
  cc.struct_size = sizeof(cc);
  cc.abi_version = UIM_ABI_VERSION_1;
  al.struct_size = sizeof(al);
  al.abi_version = UIM_ABI_VERSION_1;
  al.context = mem;
  al.allocate = allocate;
  al.deallocate = deallocate;
  al.instance_budget_bytes = budget;
  if (uim_core_create(&cc, &al, core) != UIM_OK ||
      uim_core_init(*core) != UIM_OK)
    return 0;
  rc.struct_size = sizeof(rc);
  rc.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  rc.event_capacity = 2;
  rc.max_event_payload_bytes = 64;
  rc.timer_capacity = 2;
  rc.operation_capacity = 2;
  rc.completion_capacity = 2;
  rc.max_request_bytes = 8;
  rc.max_result_bytes = 8;
  rc.time_domain_id = domain;
  rc.epoch_id = 1;
  return uim_core_runtime_open(*core, &rc, rt) == UIM_OK;
}
static void init_request(uim_provider_request_v1_t *v) {
  memset(v, 0, sizeof(*v));
  v->struct_size = sizeof(*v);
  v->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
}
static void init_completion(uim_completion_view_v1_t *v) {
  memset(v, 0, sizeof(*v));
  v->struct_size = sizeof(*v);
  v->abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
}
int main(void) {
  uim_core_t *a = NULL, *b = NULL;
  uim_core_runtime_t *ra = NULL, *rb = NULL;
  uim_core_runtime_config_v1_t bad = {0};
  uim_core_runtime_t *none = NULL;
  uim_time_point_v1_t now = {0};
  uim_core_poll_result_v1_t poll = {0}, snapshot;
  uim_operation_id_v1_t id = {{0, 0}}, other = {{0, 0}};
  uim_provider_request_v1_t req;
  uim_completion_view_v1_t done;
  uim_event_view_v1_t event = {0};
  uim_operation_view_v1_t view = {0};
  uint64_t required = 99, cancelled = 99;
  char reqbuf[8] = {0}, result[8] = {0};
  allocator_state_t mem_a = {0}, mem_b = {0};
  CHECK(uim_core_runtime_abi_version() == UIM_CORE_RUNTIME_ABI_VERSION_1);
  bad.struct_size = sizeof(bad);
  bad.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  CHECK(uim_core_runtime_open(NULL, &bad, &none) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(setup(&a, &ra, 10, &mem_a, UINT64_C(1) << 24));
  CHECK(setup(&b, &rb, 10, &mem_b, UINT64_C(1) << 24));
  bad.event_capacity = 2;
  bad.max_event_payload_bytes = 64;
  bad.timer_capacity = 2;
  bad.operation_capacity = 2;
  bad.completion_capacity = 2;
  bad.max_request_bytes = 8;
  bad.max_result_bytes = 8;
  bad.time_domain_id = 10;
  bad.epoch_id = 1;
  CHECK(uim_core_runtime_open(a, &bad, &none) == UIM_ERR_BUSY && none == NULL);
  CHECK(uim_core_destroy(&a) == UIM_ERR_BUSY);
  CHECK(uim_core_start(a) == UIM_OK);
  CHECK(uim_core_start(b) == UIM_OK);
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = 11;
  now.epoch_id = 1;
  now.nanoseconds = 5;
  poll.struct_size = sizeof(poll);
  poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  poll.next_wake.struct_size = sizeof(poll.next_wake);
  poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  poll.next_wake.reserved[0] = 1;
  snapshot = poll;
  CHECK(uim_core_runtime_poll(ra, &now, 1, &poll) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(memcmp(&poll, &snapshot, sizeof(poll)) == 0);
  poll.next_wake.reserved[0] = 0;
  snapshot = poll;
  CHECK(uim_core_runtime_poll(ra, &now, 1, &poll) ==
        UIM_CORE_RUNTIME_ERR_TIME_DOMAIN_MISMATCH);
  CHECK(memcmp(&poll, &snapshot, sizeof(poll)) == 0);
  event.struct_size = sizeof(event);
  event.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  event.type = 77;
  required = 88;
  event.struct_size--;
  CHECK(uim_core_runtime_event_pop(ra, &event, NULL, 0, &required) ==
        UIM_ERR_ABI_MISMATCH);
  CHECK(event.type == 77 && required == 88);
  event.struct_size++;
  CHECK(uim_core_runtime_event_pop(ra, &event, NULL, 0, &required) ==
        UIM_CORE_RUNTIME_ERR_EMPTY);
  CHECK(event.type == 77 && required == 88);
  now.time_domain_id = 10;
  CHECK(uim_core_runtime_poll(ra, &now, 1, &poll) == UIM_OK);
  now.nanoseconds = 4;
  CHECK(uim_core_runtime_poll(ra, &now, 1, &poll) ==
        UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION);
  now.nanoseconds = 5;
  CHECK(uim_core_runtime_operation_submit(ra, 7, 2, "abc", 3, &id) == UIM_OK);
  CHECK(uim_core_runtime_operation_cancel(NULL, &id) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_runtime_operation_mark_unknown(NULL, &id, 1) ==
        UIM_ERR_INVALID_ARGUMENT);
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  CHECK(uim_core_runtime_operation_status(rb, &id, &view) ==
        UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_runtime_provider_respond(rb, &id, UIM_PROVIDER_OUTCOME_SUCCESS,
                                          0, NULL, 0) == UIM_ERR_INVALID_ARGUMENT);
  init_request(&req);
  memset(reqbuf, 0xa5, sizeof(reqbuf));
  required = 99;
  CHECK(
      uim_core_runtime_provider_request_next(ra, &req, reqbuf, 1, &required) ==
      UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL);
  CHECK(required == 3 && req.provider_id == 0 &&
        (unsigned char)reqbuf[0] == 0xa5U);
  init_request(&req);
  CHECK(uim_core_runtime_provider_request_next(ra, &req, reqbuf, sizeof(reqbuf),
                                               &required) == UIM_OK);
  CHECK(req.provider_id == 7 && req.operation_kind == 2 &&
        req.request_size == 3 && memcmp(reqbuf, "abc", 3) == 0);
  req.provider_id = 88;
  required = 99;
  CHECK(uim_core_runtime_provider_request_next(ra, &req, reqbuf, sizeof(reqbuf),
                                               &required) ==
        UIM_CORE_RUNTIME_ERR_EMPTY);
  CHECK(req.provider_id == 88 && required == 99);
  CHECK(uim_core_runtime_operation_status(ra, &id, &view) == UIM_OK &&
        view.state == UIM_OPERATION_STATE_RUNNING);
  CHECK(uim_core_runtime_provider_respond(ra, &id, UIM_PROVIDER_OUTCOME_SUCCESS,
                                          42, "xy", 2) == UIM_OK);
  init_completion(&done);
  CHECK(uim_core_runtime_completion_peek(ra, &done) == UIM_OK);
  CHECK(done.id.opaque[0] == id.opaque[0] &&
        done.id.opaque[1] == id.opaque[1] &&
        done.terminal_state == UIM_OPERATION_STATE_SUCCEEDED &&
        done.result_code == 42);
  required = 99;
  CHECK(uim_core_runtime_completion_consume(ra, &id, result, 1, &required) ==
        UIM_CORE_RUNTIME_ERR_BUFFER_TOO_SMALL);
  CHECK(required == 2 && result[0] == 0);
  CHECK(uim_core_runtime_completion_consume(ra, &id, result, sizeof(result),
                                            &required) == UIM_OK);
  CHECK(required == 2 && memcmp(result, "xy", 2) == 0);
  init_completion(&done);
  done.result_code = 88;
  CHECK(uim_core_runtime_completion_peek(ra, &done) ==
        UIM_CORE_RUNTIME_ERR_EMPTY);
  CHECK(done.result_code == 88);
  CHECK(uim_core_runtime_provider_respond(ra, &id, UIM_PROVIDER_OUTCOME_SUCCESS,
                                          0, NULL,
                                          0) == UIM_ERR_INVALID_ARGUMENT);
  CHECK(uim_core_runtime_operation_submit(ra, 7, 2, "cancel", 6, &other) ==
        UIM_OK);
  init_request(&req);
  CHECK(uim_core_runtime_provider_request_next(ra, &req, reqbuf, sizeof(reqbuf),
                                               &required) == UIM_OK);
  CHECK(uim_core_runtime_operation_cancel(ra, &other) == UIM_OK);
  CHECK(uim_core_runtime_operation_cancel(ra, &other) == UIM_OK);
  {
    uim_provider_cancel_v1_t cancel = {0};
    cancel.struct_size = sizeof(cancel);
    cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    CHECK(uim_core_runtime_provider_cancel_next(ra, &cancel) == UIM_OK);
    CHECK(cancel.provider_id == 7 && cancel.request_size == 0 &&
          cancel.operation_id.opaque[1] == other.opaque[1]);
    CHECK(uim_core_runtime_operation_mark_unknown(
              ra, &other, UIM_OPERATION_UNKNOWN_REASON_HOST) == UIM_OK);
    CHECK(uim_core_runtime_operation_status(ra, &other, &view) == UIM_OK &&
          view.state == UIM_OPERATION_STATE_OUTCOME_UNKNOWN);
    CHECK(uim_core_runtime_quiesce(ra) == UIM_OK);
    CHECK(uim_core_runtime_close(&ra) == UIM_ERR_BUSY);
    CHECK(uim_core_request_stop(a) == UIM_ERR_BUSY);
    CHECK(uim_core_runtime_provider_respond(ra, &other,
                                            UIM_PROVIDER_OUTCOME_CANCELLED, 0,
                                            NULL, 0) == UIM_OK);
    init_completion(&done);
    CHECK(uim_core_runtime_completion_peek(ra, &done) == UIM_OK &&
          done.terminal_state == UIM_OPERATION_STATE_CANCELLED);
    CHECK(uim_core_runtime_completion_consume(ra, &other, NULL, 0, &required) ==
          UIM_OK);
  }
  CHECK(uim_core_runtime_quiesce(ra) == UIM_OK);
  CHECK(uim_core_runtime_quiesce(rb) == UIM_OK);
  CHECK(uim_core_runtime_cancel_timers(ra, &cancelled) == UIM_OK &&
        cancelled == 0);
  CHECK(uim_core_request_stop(a) == UIM_OK);
  CHECK(uim_core_request_stop(b) == UIM_OK);
  CHECK(uim_core_runtime_close(&ra) == UIM_OK);
  CHECK(uim_core_runtime_close(&rb) == UIM_OK);
  CHECK(uim_core_destroy(&a) == UIM_OK);
  CHECK(uim_core_destroy(&b) == UIM_OK);
  CHECK(mem_a.live == 0 && mem_b.live == 0);
  {
    size_t fail_call;
    for (fail_call = 2U; fail_call <= 6U; ++fail_call) {
      uim_core_t *core = NULL;
      uim_core_runtime_t *rt = NULL;
      uim_core_config_v1_t cc = {0};
      uim_allocator_v1_t al = {0};
      uim_core_state_t state;
      allocator_state_t mem = {0};
      uim_core_runtime_config_v1_t rc = {0};
      cc.struct_size = sizeof(cc);
      cc.abi_version = UIM_ABI_VERSION_1;
      al.struct_size = sizeof(al);
      al.abi_version = UIM_ABI_VERSION_1;
      al.context = &mem;
      al.allocate = allocate;
      al.deallocate = deallocate;
      al.instance_budget_bytes = UINT64_C(1) << 24;
      CHECK(uim_core_create(&cc, &al, &core) == UIM_OK);
      CHECK(uim_core_init(core) == UIM_OK);
      mem.fail_on = fail_call;
      rc.struct_size = sizeof(rc);
      rc.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
      rc.event_capacity = 2;
      rc.max_event_payload_bytes = 64;
      rc.timer_capacity = 2;
      rc.operation_capacity = 2;
      rc.completion_capacity = 2;
      rc.max_request_bytes = 8;
      rc.max_result_bytes = 8;
      rc.time_domain_id = 90;
      rc.epoch_id = 1;
      {
        uim_status_t open_status = uim_core_runtime_open(core, &rc, &rt);
        if (open_status != UIM_ERR_OUT_OF_MEMORY)
          fprintf(stderr, "fail call %zu returned %d runtime=%p\n", fail_call,
                  open_status, (void *)rt);
        CHECK(open_status == UIM_ERR_OUT_OF_MEMORY);
      }
      CHECK(rt == NULL && uim_core_get_state(core, &state) == UIM_OK &&
            state == UIM_STATE_READY);
      CHECK(uim_core_destroy(&core) == UIM_OK && mem.live == 0);
    }
  }
  {
    uim_core_t *core = NULL;
    uim_core_runtime_t *rt = NULL;
    uim_core_config_v1_t cc = {0};
    uim_allocator_v1_t al = {0};
    uim_core_runtime_config_v1_t rc = bad;
    allocator_state_t mem = {0};
    cc.struct_size = sizeof(cc);
    cc.abi_version = UIM_ABI_VERSION_1;
    al.struct_size = sizeof(al);
    al.abi_version = UIM_ABI_VERSION_1;
    al.context = &mem;
    al.allocate = allocate;
    al.deallocate = deallocate;
    al.instance_budget_bytes = 256;
    CHECK(uim_core_create(&cc, &al, &core) == UIM_OK);
    CHECK(uim_core_init(core) == UIM_OK);
    CHECK(uim_core_runtime_open(core, &rc, &rt) == UIM_ERR_BUDGET_EXCEEDED);
    CHECK(rt == NULL && uim_core_destroy(&core) == UIM_OK && mem.live == 0);
  }
  (void)other;
  puts("PASS Core Runtime C ABI lifecycle, isolation, Poll, request and "
       "completion");
  return 0;
}
