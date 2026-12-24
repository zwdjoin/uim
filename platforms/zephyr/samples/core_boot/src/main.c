#include "uim/core_runtime.h"
#include <uim/zephyr_pool.h>
#include <uim/zephyr_runtime.h>
#include <uim/zephyr_clock.h>

#include <string.h>
#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

static uint8_t uim_core_region[CONFIG_UIM_CORE_HEAP_SIZE]
    __aligned(16) __attribute__((section(".noinit.uim_core_pool")));
static uim_zephyr_pool_t uim_core_pool;
static uim_zephyr_pool_record_t
    uim_core_records[CONFIG_UIM_CORE_POOL_MAX_ALLOCS];
static uint64_t owner_generation;
static uint64_t owner_now_ns;
static uim_zephyr_clock_t sample_clock;
static unsigned int completed_count;
static uint64_t previous_generation;
static uim_operation_id_v1_t previous_operation;
static uim_periodic_source_id_v1_t wake_sources[2];
static uim_zephyr_runtime_stats_t last_runtime_stats;
static uim_zephyr_runtime_stats_t total_runtime_stats;
static uim_core_runtime_t *owner_runtime;
static k_tid_t transport_owner_thread;
static atomic_t transport_dispatch_count;
static atomic_t transport_wrong_thread;
static atomic_t transport_wrong_runtime;
static atomic_t transport_wrong_budget;
static atomic_t transport_expected;
static atomic_t transport_processed;
static atomic_t transport_rejected;
static atomic_t transport_producers_done;
static atomic_t transport_producer_wakes;
static atomic_t transport_producer_wake_errors;
static atomic_t provider_completions_done;

typedef struct transport_producer_context {
  uint64_t generation;
  uint32_t first_value;
} transport_producer_context_t;

K_MSGQ_DEFINE(transport_test_queue, sizeof(uint32_t), 8U, 4U);
K_THREAD_STACK_DEFINE(transport_producer_stack_a, 1024U);
K_THREAD_STACK_DEFINE(transport_producer_stack_b, 1024U);
static struct k_thread transport_producer_thread_a;
static struct k_thread transport_producer_thread_b;
static transport_producer_context_t transport_producer_a;
static transport_producer_context_t transport_producer_b;

static void *core_allocate(void *context, size_t size, size_t alignment) {
  return uim_zephyr_pool_alloc((uim_zephyr_pool_t *)context, size, alignment);
}

static void core_deallocate(void *context, void *ptr, size_t size,
                            size_t alignment) {
  (void)uim_zephyr_pool_free((uim_zephyr_pool_t *)context, ptr, size, alignment);
}

static void owner_started(uim_core_t *core, uim_core_runtime_t *runtime,
                          uint64_t generation, void *context) {
  uim_operation_id_v1_t operation;
  uim_operation_id_v1_t cancel_operation;
  uim_operation_id_v1_t timeout_operation;
  uim_operation_id_v1_t delayed_operation;
  uim_status_t status;
  (void)context;
  owner_generation = generation;
  owner_runtime = runtime;
  transport_owner_thread = k_current_get();
  memset(&sample_clock, 0, sizeof(sample_clock));
  if (!uim_zephyr_clock_observe(&sample_clock, k_uptime_get_32(), generation,
                                &owner_now_ns)) {
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  completed_count = 0U;
  if (previous_generation == 0U) {
    uim_operation_id_v1_t stale = {{UINT64_C(0x1234), UINT64_C(0x5678)}};
    for (unsigned int i = 0U; i < CONFIG_UIM_ZEPHYR_EVENT_CAPACITY; ++i) {
      if (uim_zephyr_runtime_provider_complete(
              generation + 1U, &stale, UIM_PROVIDER_OUTCOME_SUCCESS,
              0U, NULL, 0U) != 0) {
        (void)uim_zephyr_runtime_request_stop();
        return;
      }
    }
    if (uim_zephyr_runtime_provider_complete(
            generation + 1U, &stale, UIM_PROVIDER_OUTCOME_SUCCESS,
            0U, NULL, 0U) != -ENOSPC) {
      (void)uim_zephyr_runtime_request_stop();
      return;
    }
  }
  if (previous_generation != 0U &&
      uim_zephyr_runtime_provider_complete(
          previous_generation, &previous_operation,
          UIM_PROVIDER_OUTCOME_SUCCESS, 0U, "late", 4U) != 0) {
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "ping", 4U,
                                             &operation);
  if (status == UIM_OK && previous_generation == 0U)
    previous_operation = operation;
  if (status == UIM_OK)
    status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "cancel", 6U,
                                               &cancel_operation);
  if (status == UIM_OK)
    status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "timeout", 7U,
                                               &timeout_operation);
  if (status == UIM_OK)
    status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "delay", 5U,
                                               &delayed_operation);
  if (status != UIM_OK) {
    printk("UIM_ZEPHYR_FAIL operation_submit=%d\n", (int)status);
    (void)uim_zephyr_runtime_request_stop();
  } else {
    printk("UIM_ZEPHYR_START generation=%llu core=%p\n",
           (unsigned long long)generation, (void *)core);
  }
}

static uint32_t transport_service(uim_core_runtime_t *runtime,
                                  uint64_t generation,
                                  uint32_t work_budget, void *context) {
  uint32_t processed = 0U;
  uint32_t item;
  (void)context;
  if (k_current_get() != transport_owner_thread)
    atomic_set(&transport_wrong_thread, 1);
  if (runtime != owner_runtime || generation != owner_generation)
    atomic_set(&transport_wrong_runtime, 1);
  if (work_budget != 3U) atomic_set(&transport_wrong_budget, 1);
  atomic_inc(&transport_dispatch_count);
  while (processed < work_budget &&
         k_msgq_get(&transport_test_queue, &item, K_NO_WAIT) == 0) {
    (void)item;
    processed++;
    atomic_inc(&transport_processed);
  }
  return processed;
}

static void transport_producer_entry(void *arg, void *unused_b, void *unused_c) {
  const transport_producer_context_t *producer = arg;
  (void)unused_b;
  (void)unused_c;
  for (uint32_t i = 0U; i < 4U; ++i) {
    const uint32_t item = producer->first_value + i;
    atomic_inc(&transport_expected);
    if (k_msgq_put(&transport_test_queue, &item, K_NO_WAIT) != 0) {
      atomic_dec(&transport_expected);
      atomic_inc(&transport_rejected);
      continue;
    }
    if (uim_zephyr_runtime_wake(producer->generation) == 0)
      atomic_inc(&transport_producer_wakes);
    else
      atomic_inc(&transport_producer_wake_errors);
  }
  atomic_inc(&transport_producers_done);
}

static void provider_request(uim_core_runtime_t *runtime,
                             const uim_provider_request_v1_t *request,
                             const void *payload, uint64_t generation,
                             void *context) {
  (void)context;
  if (!uim_zephyr_clock_observe(&sample_clock, k_uptime_get_32(), generation,
                                &owner_now_ns)) return;
  printk("UIM_PROVIDER_REQUEST generation=%llu provider=%llu sequence=%llu size=%llu\n",
         (unsigned long long)generation,
         (unsigned long long)request->provider_id,
         (unsigned long long)request->sequence,
         (unsigned long long)request->request_size);
  if (request->request_size == 4U && memcmp(payload, "ping", 4U) == 0) {
    uim_periodic_source_config_v1_t source_config;
    memset(&source_config, 0, sizeof(source_config));
    source_config.struct_size = (uint32_t)sizeof(source_config);
    source_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.provider_id = 99U;
    source_config.operation_kind = 1U;
    source_config.period_ns = UINT64_C(1000000000);
    source_config.first_deadline.struct_size =
        (uint32_t)sizeof(source_config.first_deadline);
    source_config.first_deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.first_deadline.time_domain_id = 1U;
    source_config.first_deadline.epoch_id = generation;
    source_config.first_deadline.nanoseconds = owner_now_ns;
    source_config.template_bytes = "a";
    source_config.template_size = 1U;
    uim_status_t source_status = uim_core_runtime_periodic_source_start(
        runtime, &source_config, &wake_sources[0]);
    if (source_status != UIM_OK) {
      printk("UIM_ZEPHYR_FAIL source_a=%d now=%llu\n", (int)source_status,
             (unsigned long long)owner_now_ns);
      return;
    }
    source_config.template_bytes = "b";
    source_status = uim_core_runtime_periodic_source_start(
        runtime, &source_config, &wake_sources[1]);
    if (source_status != UIM_OK) {
      printk("UIM_ZEPHYR_FAIL source_b=%d now=%llu\n", (int)source_status,
             (unsigned long long)owner_now_ns);
      return;
    }
    if (uim_zephyr_runtime_provider_complete(
            generation, &request->operation_id, UIM_PROVIDER_OUTCOME_SUCCESS,
            0U, "pong", 4U) == 0) return;
  } else if (request->request_size == 6U &&
             memcmp(payload, "cancel", 6U) == 0) {
    if (uim_core_runtime_operation_cancel(runtime, &request->operation_id) ==
        UIM_OK) return;
  } else if (request->request_size == 7U &&
             memcmp(payload, "timeout", 7U) == 0) {
    printk("UIM_PROVIDER_TIMEOUT_ARMED generation=%llu\n",
           (unsigned long long)generation);
    return;
  } else if (request->request_size == 5U &&
             memcmp(payload, "delay", 5U) == 0) {
    /* Queue the reply after its deadline while the owner callback is still
     * running; it must be marked UNKNOWN before the reply is applied. */
    k_busy_wait(2000U);
    (void)uim_zephyr_runtime_provider_complete(
        generation, &request->operation_id, UIM_PROVIDER_OUTCOME_SUCCESS,
        0U, "late", 4U);
    printk("UIM_PROVIDER_LATE_QUEUED generation=%llu\n",
           (unsigned long long)generation);
    return;
  } else if (request->provider_id == 99U && request->request_size == 1U &&
             (*(const char *)payload == 'a' || *(const char *)payload == 'b')) {
    const size_t source_index = *(const char *)payload == 'a' ? 0U : 1U;
    if (uim_core_runtime_periodic_source_stop(
            runtime, &wake_sources[source_index]) == UIM_OK) return;
  }
  {
    printk("UIM_ZEPHYR_FAIL provider request handling\n");
    (void)uim_zephyr_runtime_request_stop();
  }
}

static void provider_cancel(const uim_provider_cancel_v1_t *cancel,
                            uint64_t generation, void *context) {
  (void)context;
  printk("UIM_PROVIDER_CANCEL generation=%llu sequence=%llu\n",
         (unsigned long long)generation,
         (unsigned long long)cancel->sequence);
  (void)uim_zephyr_runtime_provider_complete(
      generation, &cancel->operation_id, UIM_PROVIDER_OUTCOME_CANCELLED,
      0U, NULL, 0U);
  (void)uim_zephyr_runtime_provider_complete(
      generation, &cancel->operation_id, UIM_PROVIDER_OUTCOME_SUCCESS,
      0U, "late", 4U);
}

static void completion(const uim_completion_view_v1_t *view,
                       const void *result, void *context) {
  uim_periodic_source_view_v1_t source_view;
  (void)context;
  printk("UIM_PROVIDER_DONE generation=%llu state=%u size=%llu payload=%.*s\n",
         (unsigned long long)owner_generation, view->terminal_state,
         (unsigned long long)view->result_size, (int)view->result_size,
         (const char *)result);
  completed_count++;
  for (size_t i = 0U; i < ARRAY_SIZE(wake_sources); ++i) {
    uim_status_t source_status;
    if (wake_sources[i].opaque[0] == 0U && wake_sources[i].opaque[1] == 0U)
      continue;
    memset(&source_view, 0, sizeof(source_view));
    source_view.struct_size = (uint32_t)sizeof(source_view);
    source_view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_status = uim_core_runtime_periodic_source_status(
        owner_runtime, &wake_sources[i], &source_view);
    printk("UIM_SOURCE_STATUS index=%u status=%d state=%u\n", (unsigned int)i,
           (int)source_status,
           source_view.state);
    if (source_status == UIM_OK &&
        source_view.state == UIM_PERIODIC_SOURCE_STATE_STOPPED) {
      const uim_status_t release_status =
          uim_core_runtime_periodic_source_release(owner_runtime,
                                                   &wake_sources[i]);
      printk("UIM_SOURCE_RELEASE index=%u status=%d\n", (unsigned int)i,
             (int)release_status);
      if (release_status == UIM_OK) memset(&wake_sources[i], 0,
                                           sizeof(wake_sources[i]));
    }
  }
  if (completed_count == 6U) atomic_set(&provider_completions_done, 1);
}

static void provider_timeout(uim_core_runtime_t *runtime,
                             const uim_operation_id_v1_t *operation,
                             void *context) {
  uim_operation_view_v1_t view;
  (void)context;
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_operation_status(runtime, operation, &view) != UIM_OK ||
      view.state != UIM_OPERATION_STATE_OUTCOME_UNKNOWN) {
    printk("UIM_ZEPHYR_FAIL timeout state=%u completions=%u\n", view.state,
           completed_count);
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  printk("UIM_PROVIDER_TIMEOUT state=%u\n", view.state);
  /* A late provider reply resolves UNKNOWN; it must not be mistaken for a
   * reply that arrived before the deadline. */
  (void)uim_zephyr_runtime_provider_complete(
      owner_generation, operation, UIM_PROVIDER_OUTCOME_SUCCESS, 0U,
      "late", 4U);
}

static void owner_stopped(uim_status_t status, void *context) {
  uim_zephyr_pool_stats_t stats;
  (void)context;
  uim_zephyr_pool_get_stats(&uim_core_pool, &stats);
  uim_zephyr_runtime_get_stats(&last_runtime_stats);
  total_runtime_stats.provider_timeouts += last_runtime_stats.provider_timeouts;
  total_runtime_stats.stale_generation_callbacks +=
      last_runtime_stats.stale_generation_callbacks;
  total_runtime_stats.rejected_completions +=
      last_runtime_stats.rejected_completions;
  total_runtime_stats.queue_full += last_runtime_stats.queue_full;
  total_runtime_stats.poll_count += last_runtime_stats.poll_count;
  total_runtime_stats.immediate_work_polls +=
      last_runtime_stats.immediate_work_polls;
  printk("UIM_ZEPHYR_STOP status=%d pool_live=%u pool_peak=%u\n", (int)status,
         (unsigned int)stats.allocation_count, (unsigned int)stats.peak_bytes);
  printk("UIM_ZEPHYR_EVENTS timeout=%u stale_generation=%u rejected=%u full=%u polls=%u immediate=%u\n",
         total_runtime_stats.provider_timeouts,
         total_runtime_stats.stale_generation_callbacks,
         total_runtime_stats.rejected_completions, total_runtime_stats.queue_full,
         total_runtime_stats.poll_count,
         total_runtime_stats.immediate_work_polls);
  printk("UIM_ZEPHYR_POLL immediate=%u polls=%u\n",
         total_runtime_stats.immediate_work_polls,
         total_runtime_stats.poll_count);
}

static int exercise_close_busy_recovery(void) {
  uim_allocator_v1_t allocator;
  uim_core_config_v1_t core_config;
  uim_core_runtime_config_v1_t runtime_config;
  uim_core_t *core = NULL;
  uim_core_runtime_t *runtime = NULL;
  uim_operation_id_v1_t operation;
  uim_provider_request_v1_t request;
  uim_provider_cancel_v1_t cancel;
  uim_completion_view_v1_t completion_view;
  uim_zephyr_pool_stats_t pool_stats;
  uint8_t request_bytes[16];
  uint64_t required = 0U;

  uim_zephyr_pool_init(&uim_core_pool, uim_core_region, sizeof(uim_core_region),
                       uim_core_records, ARRAY_SIZE(uim_core_records));
  memset(&allocator, 0, sizeof(allocator));
  memset(&core_config, 0, sizeof(core_config));
  memset(&runtime_config, 0, sizeof(runtime_config));
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &uim_core_pool;
  allocator.allocate = core_allocate;
  allocator.deallocate = core_deallocate;
  allocator.instance_budget_bytes = CONFIG_UIM_CORE_HEAP_SIZE;
  core_config.struct_size = (uint32_t)sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  runtime_config.struct_size = (uint32_t)sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = 2U;
  runtime_config.max_event_payload_bytes = 64U;
  runtime_config.timer_capacity = 2U;
  runtime_config.operation_capacity = 2U;
  runtime_config.completion_capacity = 2U;
  runtime_config.max_request_bytes = sizeof(request_bytes);
  runtime_config.max_result_bytes = 16U;
  runtime_config.time_domain_id = 91U;
  runtime_config.epoch_id = 1U;
  printk("UIM_ZEPHYR_CLOSE_TEST begin\n");
  uim_status_t step_status = uim_core_create(&core_config, &allocator, &core);
  printk("UIM_ZEPHYR_CLOSE_TEST create=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_init(core);
  printk("UIM_ZEPHYR_CLOSE_TEST init=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_runtime_open(core, &runtime_config, &runtime);
  printk("UIM_ZEPHYR_CLOSE_TEST open=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_start(core);
  printk("UIM_ZEPHYR_CLOSE_TEST start=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "hold", 4U,
                                                  &operation);
  printk("UIM_ZEPHYR_CLOSE_TEST submitted=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  memset(&request, 0, sizeof(request));
  request.struct_size = (uint32_t)sizeof(request);
  request.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_provider_request_next(runtime, &request, request_bytes,
                                             sizeof(request_bytes),
                                             &required) != UIM_OK ||
      uim_core_runtime_operation_cancel(runtime, &operation) != UIM_OK)
    return 0;
  printk("UIM_ZEPHYR_CLOSE_TEST cancel_queued\n");
  memset(&cancel, 0, sizeof(cancel));
  cancel.struct_size = (uint32_t)sizeof(cancel);
  cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_provider_cancel_next(runtime, &cancel) != UIM_OK ||
      cancel.operation_id.opaque[0] != operation.opaque[0] ||
      cancel.operation_id.opaque[1] != operation.opaque[1] ||
      uim_core_runtime_operation_mark_unknown(
          runtime, &operation, UIM_OPERATION_UNKNOWN_REASON_HOST) != UIM_OK ||
      uim_core_runtime_quiesce(runtime) != UIM_OK ||
      uim_core_runtime_close(&runtime) != UIM_ERR_BUSY || runtime == NULL ||
      uim_core_runtime_provider_respond(
          runtime, &operation, UIM_PROVIDER_OUTCOME_CANCELLED, 0U, NULL,
          0U) != UIM_OK)
    return 0;
  printk("UIM_ZEPHYR_CLOSE_TEST busy_close_recovered\n");
  memset(&completion_view, 0, sizeof(completion_view));
  completion_view.struct_size = (uint32_t)sizeof(completion_view);
  completion_view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_completion_peek(runtime, &completion_view) != UIM_OK ||
      completion_view.terminal_state != UIM_OPERATION_STATE_CANCELLED ||
      completion_view.id.opaque[0] != operation.opaque[0] ||
      completion_view.id.opaque[1] != operation.opaque[1] ||
      uim_core_runtime_completion_consume(runtime, &operation, NULL, 0U,
                                          &required) != UIM_OK ||
      uim_core_request_stop(core) != UIM_OK ||
      uim_core_runtime_close(&runtime) != UIM_OK ||
      uim_core_destroy(&core) != UIM_OK)
    return 0;
  uim_zephyr_pool_get_stats(&uim_core_pool, &pool_stats);
  if (pool_stats.allocation_count != 0U || pool_stats.committed_bytes != 0U)
    return 0;
  printk("UIM_ZEPHYR_FAULT close_busy_recovery status=%d pool_live=%u\n",
         (int)UIM_ERR_BUSY, (unsigned int)pool_stats.allocation_count);
  return 1;
}

int main(void) {
  uim_zephyr_runtime_config_t config;
  uim_status_t status;
  uint64_t generation;
  /* Exercise the real Core creation failure path with a deliberately
   * undersized bounded allocator before the normal lifecycle runs. */
  uint8_t exhausted_region[8] __aligned(16);
  uim_zephyr_pool_t exhausted_pool;
  uim_zephyr_pool_record_t exhausted_records[2];
  uim_allocator_v1_t exhausted_allocator;
  uim_core_config_v1_t exhausted_core_config;
  uim_core_t *failed_core = NULL;
  uim_zephyr_pool_stats_t exhausted_stats;

  memset(&exhausted_allocator, 0, sizeof(exhausted_allocator));
  memset(&exhausted_core_config, 0, sizeof(exhausted_core_config));
  uim_zephyr_pool_init(&exhausted_pool, exhausted_region,
                       sizeof(exhausted_region), exhausted_records,
                       ARRAY_SIZE(exhausted_records));
  exhausted_allocator.struct_size = (uint32_t)sizeof(exhausted_allocator);
  exhausted_allocator.abi_version = UIM_ABI_VERSION_1;
  exhausted_allocator.context = &exhausted_pool;
  exhausted_allocator.allocate = core_allocate;
  exhausted_allocator.deallocate = core_deallocate;
  exhausted_allocator.instance_budget_bytes = sizeof(exhausted_region);
  exhausted_core_config.struct_size = (uint32_t)sizeof(exhausted_core_config);
  exhausted_core_config.abi_version = UIM_ABI_VERSION_1;
  status = uim_core_create(&exhausted_core_config, &exhausted_allocator,
                           &failed_core);
  uim_zephyr_pool_get_stats(&exhausted_pool, &exhausted_stats);
  if (status == UIM_OK || failed_core != NULL ||
      exhausted_stats.allocation_count != 0U ||
      exhausted_stats.committed_bytes != 0U) return 5;
  printk("UIM_ZEPHYR_FAULT memory_exhaustion status=%d pool_live=%u\n",
         (int)status, (unsigned int)exhausted_stats.allocation_count);
  if (!exercise_close_busy_recovery()) return 6;

  uim_zephyr_pool_init(&uim_core_pool, uim_core_region, sizeof(uim_core_region),
                       uim_core_records, ARRAY_SIZE(uim_core_records));
  memset(&config, 0, sizeof(config));
  config.allocator.struct_size = (uint32_t)sizeof(config.allocator);
  config.allocator.abi_version = UIM_ABI_VERSION_1;
  config.allocator.context = &uim_core_pool;
  config.allocator.allocate = core_allocate;
  config.allocator.deallocate = core_deallocate;
  config.allocator.instance_budget_bytes = CONFIG_UIM_CORE_HEAP_SIZE;
  config.core.struct_size = (uint32_t)sizeof(config.core);
  config.core.abi_version = UIM_ABI_VERSION_1;
  config.runtime.struct_size = (uint32_t)sizeof(config.runtime);
  config.runtime.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  config.runtime.event_capacity = CONFIG_UIM_ZEPHYR_EVENT_CAPACITY;
  config.runtime.max_event_payload_bytes = 64U;
  config.runtime.timer_capacity = 4U;
  config.runtime.operation_capacity = 8U;
  config.runtime.completion_capacity = 4U;
  config.runtime.max_request_bytes = CONFIG_UIM_ZEPHYR_MAX_REQUEST_BYTES;
  config.runtime.max_result_bytes = CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES;
  config.runtime.time_domain_id = 1U;
  config.started = owner_started;
  config.provider_request = provider_request;
  config.provider_cancel = provider_cancel;
  config.completion = completion;
  config.provider_timeout = provider_timeout;
  config.stopped = owner_stopped;
  config.provider_timeout_ms = 1U;
  config.transport_work_budget = 3U;
  for (unsigned int run = 0U; run < 4U; ++run) {
    uim_zephyr_pool_stats_t stats;
    uim_zephyr_runtime_stats_t runtime_stats;
    const int dispatch_run = run != 0U;
    config.transport_service = dispatch_run ? transport_service : NULL;
    k_msgq_purge(&transport_test_queue);
    atomic_clear(&transport_dispatch_count);
    atomic_clear(&transport_wrong_thread);
    atomic_clear(&transport_wrong_runtime);
    atomic_clear(&transport_wrong_budget);
    atomic_clear(&transport_expected);
    atomic_clear(&transport_processed);
    atomic_clear(&transport_rejected);
    atomic_clear(&transport_producers_done);
    atomic_clear(&transport_producer_wakes);
    atomic_clear(&transport_producer_wake_errors);
    atomic_clear(&provider_completions_done);
    if (dispatch_run) {
      for (uint32_t item = 1U; item <= 10U; ++item) {
        if (k_msgq_put(&transport_test_queue, &item, K_NO_WAIT) == 0)
          atomic_inc(&transport_expected);
        else
          atomic_inc(&transport_rejected);
      }
    }
    if (uim_zephyr_runtime_start(&config, &generation) != 0) return 1;
    if (dispatch_run) {
      if (uim_zephyr_runtime_wake(generation) != 0 ||
          uim_zephyr_runtime_wake(generation + 1U) != -EINVAL) return 1;
      transport_producer_a.generation = generation;
      transport_producer_a.first_value = 100U;
      transport_producer_b.generation = generation;
      transport_producer_b.first_value = 200U;
      if (k_thread_create(&transport_producer_thread_a,
                          transport_producer_stack_a,
                          K_THREAD_STACK_SIZEOF(transport_producer_stack_a),
                          transport_producer_entry, &transport_producer_a,
                          NULL, NULL, K_PRIO_PREEMPT(9), 0, K_NO_WAIT) == NULL ||
          k_thread_create(&transport_producer_thread_b,
                          transport_producer_stack_b,
                          K_THREAD_STACK_SIZEOF(transport_producer_stack_b),
                          transport_producer_entry, &transport_producer_b,
                          NULL, NULL, K_PRIO_PREEMPT(9), 0, K_NO_WAIT) == NULL)
        return 1;
      if (k_thread_join(&transport_producer_thread_a, K_SECONDS(1)) != 0 ||
          k_thread_join(&transport_producer_thread_b, K_SECONDS(1)) != 0)
        return 1;
    }
    for (uint32_t wait_ms = 0U;
         wait_ms < 5000U &&
         (atomic_get(&transport_processed) < atomic_get(&transport_expected) ||
          atomic_get(&provider_completions_done) == 0);
         ++wait_ms)
      k_sleep(K_MSEC(1));
    if (atomic_get(&transport_processed) != atomic_get(&transport_expected) ||
        atomic_get(&provider_completions_done) == 0) return 1;
    if (dispatch_run) {
      for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
        uim_zephyr_runtime_get_stats(&runtime_stats);
        if (runtime_stats.transport_followup_polls ==
            runtime_stats.transport_immediate_iterations) break;
        k_sleep(K_MSEC(1));
      }
      printk("UIM_ZEPHYR_TRANSPORT_POLL_CHECK immediate=%u followup=%u\n",
             runtime_stats.transport_immediate_iterations,
             runtime_stats.transport_followup_polls);
    }
    if (!dispatch_run) {
      for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
        uim_zephyr_runtime_get_stats(&runtime_stats);
        if (runtime_stats.immediate_work_polls != 0U) break;
        k_sleep(K_MSEC(1));
      }
      if (runtime_stats.immediate_work_polls == 0U) return 1;
    }
    if (uim_zephyr_runtime_request_stop() != 0) return 1;
    printk("UIM_ZEPHYR_OWNER_STARTED generation=%llu\n",
           (unsigned long long)generation);
    if (uim_zephyr_runtime_join(K_SECONDS(5), &status) != 0 || status != UIM_OK)
      return 2;
    uim_zephyr_runtime_get_stats(&runtime_stats);
    if (dispatch_run) {
      if (atomic_get(&transport_dispatch_count) < 2 ||
          atomic_get(&transport_wrong_thread) != 0 ||
          atomic_get(&transport_wrong_runtime) != 0 ||
          atomic_get(&transport_wrong_budget) != 0 ||
          atomic_get(&transport_processed) != atomic_get(&transport_expected) ||
          atomic_get(&transport_rejected) < 2 ||
          atomic_get(&transport_producer_wake_errors) != 0 ||
          runtime_stats.transport_wakes !=
              (uint32_t)(1 + atomic_get(&transport_producer_wakes)) ||
          runtime_stats.stale_transport_wakes != 1U ||
          runtime_stats.transport_dispatches == 0U ||
          runtime_stats.transport_immediate_iterations == 0U ||
          runtime_stats.transport_followup_polls !=
              runtime_stats.transport_immediate_iterations) return 4;
      {
        const uint32_t dispatches_after_join = runtime_stats.transport_dispatches;
        k_sleep(K_MSEC(2));
        uim_zephyr_runtime_get_stats(&runtime_stats);
        if (runtime_stats.transport_dispatches != dispatches_after_join) return 4;
      }
      printk("UIM_ZEPHYR_TRANSPORT_DISPATCH_OK run=%u budget=3 owner_only=1 processed=%u rejected=%u immediate=%u followup_polls=%u dispatches=%u wakes=%u stale=1\n",
             run + 1U, (unsigned int)atomic_get(&transport_processed),
             (unsigned int)atomic_get(&transport_rejected),
             runtime_stats.transport_immediate_iterations,
             runtime_stats.transport_followup_polls,
             runtime_stats.transport_dispatches, runtime_stats.transport_wakes);
    }
    uim_zephyr_pool_get_stats(&uim_core_pool, &stats);
    if (stats.allocation_count != 0U || stats.committed_bytes != 0U) return 3;
    if (run == 0U) {
      if (last_runtime_stats.queue_full != 1U ||
          last_runtime_stats.stale_generation_callbacks !=
              CONFIG_UIM_ZEPHYR_EVENT_CAPACITY ||
          last_runtime_stats.provider_timeouts < 2U ||
          last_runtime_stats.poll_count < 2U ||
          last_runtime_stats.immediate_work_polls == 0U) return 4;
      previous_generation = generation;
    }
    else if (last_runtime_stats.stale_generation_callbacks == 0U ||
             last_runtime_stats.rejected_completions == 0U) return 4;
    printk("UIM_ZEPHYR_LIFECYCLE_OK run=%u generation=%llu pool_live=%u\n",
           run + 1U, (unsigned long long)generation,
           (unsigned int)stats.allocation_count);
  }
  return 0;
}
