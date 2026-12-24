#include <uim/zephyr_runtime.h>
#include <uim/zephyr_clock.h>

#include <errno.h>
#include <limits.h>
#include <string.h>

#include <zephyr/kernel.h>

typedef struct completion_message {
  uint64_t generation;
  uint32_t received_tick;
  uim_operation_id_v1_t operation;
  uint32_t outcome;
  uint32_t result_code;
  size_t result_size;
  uint8_t result[CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES];
} completion_message_t;

typedef struct inflight_operation {
  uim_operation_id_v1_t operation;
  uint64_t deadline_ns;
  uint8_t active;
} inflight_operation_t;

K_MSGQ_DEFINE(uim_completion_queue, sizeof(completion_message_t),
              CONFIG_UIM_ZEPHYR_EVENT_CAPACITY, 4);
K_SEM_DEFINE(uim_owner_wake, 0, 1);
K_SEM_DEFINE(uim_owner_done, 0, 1);
K_MUTEX_DEFINE(uim_owner_lock);
static struct k_spinlock uim_owner_gate;
K_THREAD_STACK_DEFINE(uim_owner_stack, CONFIG_UIM_ZEPHYR_OWNER_STACK_SIZE);

static struct k_thread uim_owner_thread;
static uim_zephyr_runtime_config_t uim_config;
static uim_core_t *uim_core;
static uim_core_runtime_t *uim_runtime;
static uint64_t uim_generation;
static atomic_t uim_stop_requested;
static atomic_t uim_provider_timeouts;
static atomic_t uim_stale_callbacks;
static atomic_t uim_rejected_completions;
static atomic_t uim_queue_full;
static atomic_t uim_poll_count;
static atomic_t uim_immediate_work_polls;
static atomic_t uim_transport_dispatches;
static atomic_t uim_transport_wakes;
static atomic_t uim_stale_transport_wakes;
static atomic_t uim_rejected_transport_wakes;
static atomic_t uim_transport_immediate_iterations;
static atomic_t uim_transport_followup_polls;
static atomic_t uim_owner_state;
static uim_status_t uim_exit_status;
static inflight_operation_t uim_inflight[CONFIG_UIM_ZEPHYR_MAX_INFLIGHT];

static int same_operation(const uim_operation_id_v1_t *a,
                          const uim_operation_id_v1_t *b) {
  return a->opaque[0] == b->opaque[0] && a->opaque[1] == b->opaque[1];
}

static void inflight_remove(const uim_operation_id_v1_t *id) {
  size_t i;
  for (i = 0U; i < ARRAY_SIZE(uim_inflight); ++i)
    if (uim_inflight[i].active && same_operation(&uim_inflight[i].operation, id))
      uim_inflight[i].active = 0U;
}

static inflight_operation_t *inflight_find(const uim_operation_id_v1_t *id) {
  size_t i;
  for (i = 0U; i < ARRAY_SIZE(uim_inflight); ++i)
    if (uim_inflight[i].active && same_operation(&uim_inflight[i].operation, id))
      return &uim_inflight[i];
  return NULL;
}

static int inflight_track(const uim_operation_id_v1_t *id, uint64_t now_ns) {
  size_t i;
  uint64_t timeout_ns = (uint64_t)uim_config.provider_timeout_ms *
                        UINT64_C(1000000);
  for (i = 0U; i < ARRAY_SIZE(uim_inflight); ++i) {
    if (!uim_inflight[i].active) {
      uim_inflight[i].operation = *id;
      uim_inflight[i].deadline_ns = UINT64_MAX - now_ns < timeout_ns
                                        ? UINT64_MAX : now_ns + timeout_ns;
      uim_inflight[i].active = 1U;
      return 1;
    }
  }
  (void)uim_core_runtime_operation_mark_unknown(
      uim_runtime, id, UIM_OPERATION_UNKNOWN_REASON_HOST);
  atomic_inc(&uim_rejected_completions);
  return 0;
}

static void process_timeouts(uint64_t now_ns) {
  size_t i;
  for (i = 0U; i < ARRAY_SIZE(uim_inflight); ++i) {
    if (uim_inflight[i].active && now_ns >= uim_inflight[i].deadline_ns) {
      if (uim_core_runtime_operation_mark_unknown(
          uim_runtime, &uim_inflight[i].operation,
          UIM_OPERATION_UNKNOWN_REASON_HOST) == UIM_OK) {
        atomic_inc(&uim_provider_timeouts);
        if (uim_config.provider_timeout != NULL)
          uim_config.provider_timeout(uim_runtime,
                                      &uim_inflight[i].operation,
                                      uim_config.context);
      }
      uim_inflight[i].active = 0U;
    }
  }
}

static uint64_t next_provider_deadline(void) {
  size_t i;
  uint64_t next = UINT64_MAX;
  for (i = 0U; i < ARRAY_SIZE(uim_inflight); ++i)
    if (uim_inflight[i].active && uim_inflight[i].deadline_ns < next)
      next = uim_inflight[i].deadline_ns;
  return next;
}

static int report_completion(void) {
  uim_completion_view_v1_t view;
  uint8_t result[CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES];
  uint64_t required = 0U;
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_completion_peek(uim_runtime, &view) != UIM_OK) return 0;
  if (view.result_size > sizeof(result)) return 0;
  if (uim_core_runtime_completion_consume(uim_runtime, &view.id, result,
                                          sizeof(result), &required) != UIM_OK)
    return 0;
  if (uim_config.completion != NULL)
    uim_config.completion(&view, result, uim_config.context);
  return 1;
}

static void process_notifications(uim_zephyr_clock_t *clock) {
  completion_message_t message;
  while (k_msgq_get(&uim_completion_queue, &message, K_NO_WAIT) == 0) {
    inflight_operation_t *inflight;
    if (message.generation != uim_generation) {
      atomic_inc(&uim_stale_callbacks);
      continue;
    }
    inflight = inflight_find(&message.operation);
    if (inflight != NULL) {
      uint64_t owner_now_ns;
      const uint32_t owner_tick = k_uptime_get_32();
      const uint32_t age_ms = owner_tick - message.received_tick;
      /* Modular tick subtraction is unambiguous for a queued notification
       * younger than half the 32-bit uptime range. Ambiguous/old messages are
       * conservatively treated as late. */
      if (age_ms > UINT32_C(0x7fffffff) ||
          !uim_zephyr_clock_observe(clock, owner_tick, uim_generation,
                                    &owner_now_ns) ||
          (uint64_t)age_ms > owner_now_ns / UINT64_C(1000000) ||
          owner_now_ns - (uint64_t)age_ms * UINT64_C(1000000) >=
              inflight->deadline_ns) {
        if (uim_core_runtime_operation_mark_unknown(
                uim_runtime, &message.operation,
                UIM_OPERATION_UNKNOWN_REASON_HOST) == UIM_OK)
          atomic_inc(&uim_provider_timeouts);
      }
    }
    inflight_remove(&message.operation);
    if (uim_core_runtime_provider_respond(
        uim_runtime, &message.operation, message.outcome,
        message.result_code, message.result, message.result_size) != UIM_OK)
      atomic_inc(&uim_rejected_completions);
  }
  while (report_completion()) { }
}

static void process_provider_commands(uim_zephyr_clock_t *clock) {
  uint8_t request_bytes[CONFIG_UIM_ZEPHYR_MAX_REQUEST_BYTES];
  uim_provider_request_v1_t request;
  uim_provider_cancel_v1_t cancel;
  uint64_t required;
  uim_status_t status;
  for (;;) {
    uint64_t request_now_ns;
    memset(&request, 0, sizeof(request));
    request.struct_size = (uint32_t)sizeof(request);
    request.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    status = uim_core_runtime_provider_request_next(
        uim_runtime, &request, request_bytes, sizeof(request_bytes), &required);
    if (status == UIM_CORE_RUNTIME_ERR_EMPTY) break;
    if (status != UIM_OK) { uim_exit_status = status; break; }
    if (!uim_zephyr_clock_observe(clock, k_uptime_get_32(), uim_generation,
                                  &request_now_ns)) {
      uim_exit_status = UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
      break;
    }
    if (!inflight_track(&request.operation_id, request_now_ns)) continue;
    if (uim_config.provider_request != NULL)
      uim_config.provider_request(uim_runtime, &request, request_bytes,
                                  uim_generation, uim_config.context);
    else
      process_timeouts(UINT64_MAX);
  }
  for (;;) {
    memset(&cancel, 0, sizeof(cancel));
    cancel.struct_size = (uint32_t)sizeof(cancel);
    cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    status = uim_core_runtime_provider_cancel_next(uim_runtime, &cancel);
    if (status == UIM_CORE_RUNTIME_ERR_EMPTY) break;
    if (status != UIM_OK) { uim_exit_status = status; break; }
    if (uim_config.provider_cancel != NULL)
      uim_config.provider_cancel(&cancel, uim_generation, uim_config.context);
    /* Cancellation remains pending until its completion is applied by the
     * owner. Return to the main loop instead of dispatching the same command. */
    break;
  }
}

static void cleanup_owner(void) {
  uim_status_t status;
  if (uim_runtime != NULL) {
    status = uim_core_runtime_quiesce(uim_runtime);
    if (status != UIM_OK && uim_exit_status == UIM_OK) uim_exit_status = status;
  }
  if (uim_core != NULL) {
    uim_core_state_t state;
    status = uim_core_get_state(uim_core, &state);
    if (status == UIM_OK && state == UIM_STATE_RUNNING)
      status = uim_core_request_stop(uim_core);
    if (status != UIM_OK && uim_exit_status == UIM_OK) uim_exit_status = status;
  }
  if (uim_runtime != NULL) {
    status = uim_core_runtime_close(&uim_runtime);
    if (status != UIM_OK) {
      if (uim_exit_status == UIM_OK) uim_exit_status = status;
      /* Keep the Core alive when close refuses; provider resources may remain. */
      return;
    }
  }
  if (uim_core != NULL) {
    status = uim_core_destroy(&uim_core);
    if (status != UIM_OK && uim_exit_status == UIM_OK) uim_exit_status = status;
  }
}

static void owner_entry(void *a, void *b, void *c) {
  uim_core_poll_result_v1_t poll;
  uim_time_point_v1_t now;
  uim_status_t status;
  (void)a; (void)b; (void)c;
  uim_exit_status = UIM_OK;
  memset(uim_inflight, 0, sizeof(uim_inflight));
  atomic_clear(&uim_provider_timeouts);
  atomic_clear(&uim_stale_callbacks);
  atomic_clear(&uim_rejected_completions);
  atomic_clear(&uim_queue_full);
  atomic_clear(&uim_poll_count);
  atomic_clear(&uim_immediate_work_polls);
  uim_zephyr_clock_t clock = {0};
  uim_core = NULL;
  uim_runtime = NULL;
  status = uim_core_create(&uim_config.core, &uim_config.allocator, &uim_core);
  if (status == UIM_OK) status = uim_core_init(uim_core);
  if (status == UIM_OK)
    status = uim_core_runtime_open(uim_core, &uim_config.runtime, &uim_runtime);
  if (status == UIM_OK && uim_config.prepare != NULL)
    status = uim_config.prepare(uim_core, uim_runtime, uim_generation,
                                uim_config.context);
  if (status == UIM_OK) status = uim_core_start(uim_core);
  if (status == UIM_OK) {
    uint64_t first_now_ns;
    memset(&now, 0, sizeof(now));
    now.struct_size = (uint32_t)sizeof(now);
    now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    now.time_domain_id = uim_config.runtime.time_domain_id;
    now.epoch_id = uim_generation;
    if (!uim_zephyr_clock_observe(&clock, k_uptime_get_32(), uim_generation,
                                  &first_now_ns)) {
      status = UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
    } else {
      now.nanoseconds = first_now_ns;
      memset(&poll, 0, sizeof(poll));
      poll.struct_size = (uint32_t)sizeof(poll);
      poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
      poll.next_wake.struct_size = (uint32_t)sizeof(poll.next_wake);
      poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
      status = uim_core_runtime_poll(uim_runtime, &now,
                                     CONFIG_UIM_ZEPHYR_POLL_WORK_BUDGET, &poll);
      atomic_inc(&uim_poll_count);
      if (status == UIM_OK &&
          (poll.flags & UIM_CORE_POLL_IMMEDIATE_WORK) != 0U)
        atomic_inc(&uim_immediate_work_polls);
    }
  }
  if (status != UIM_OK) uim_exit_status = status;
  if (status == UIM_OK && uim_config.started != NULL)
    uim_config.started(uim_core, uim_runtime, uim_generation, uim_config.context);
  bool transport_followup_pending = false;
  while (status == UIM_OK && atomic_get(&uim_stop_requested) == 0) {
    uint64_t next_ns;
    uint32_t transport_work = 0U;
    k_timeout_t timeout = K_FOREVER;
    memset(&now, 0, sizeof(now));
    now.struct_size = (uint32_t)sizeof(now);
    now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    now.time_domain_id = uim_config.runtime.time_domain_id;
    now.epoch_id = uim_generation;
    if (!uim_zephyr_clock_observe(&clock, k_uptime_get_32(), uim_generation,
                                  &next_ns)) {
      uim_exit_status = UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
      break;
    }
    now.nanoseconds = next_ns;
    process_notifications(&clock);
    if (!uim_zephyr_clock_observe(&clock, k_uptime_get_32(), uim_generation,
                                  &next_ns)) {
      uim_exit_status = UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
      break;
    }
    now.nanoseconds = next_ns;
    process_provider_commands(&clock);
    if (uim_exit_status != UIM_OK) break;
    /* Provider callbacks may enqueue a completion while the owner is
     * dispatching requests. Classify its arrival time before expiring other
     * in-flight operations. */
    process_notifications(&clock);
    if (!uim_zephyr_clock_observe(&clock, k_uptime_get_32(), uim_generation,
                                  &next_ns)) {
      uim_exit_status = UIM_CORE_RUNTIME_ERR_CLOCK_REGRESSION;
      break;
    }
    now.nanoseconds = next_ns;
    process_timeouts(now.nanoseconds);
    while (report_completion()) { }
    memset(&poll, 0, sizeof(poll));
    poll.struct_size = (uint32_t)sizeof(poll);
    poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    poll.next_wake.struct_size = (uint32_t)sizeof(poll.next_wake);
    poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    status = uim_core_runtime_poll(uim_runtime, &now,
                                   CONFIG_UIM_ZEPHYR_POLL_WORK_BUDGET, &poll);
    atomic_inc(&uim_poll_count);
    if (status != UIM_OK) { uim_exit_status = status; break; }
    if (transport_followup_pending) {
      atomic_inc(&uim_transport_followup_polls);
      transport_followup_pending = false;
    }
    if (uim_config.transport_service != NULL) {
      const uint32_t transport_budget =
          uim_config.transport_work_budget != 0U
              ? uim_config.transport_work_budget
              : CONFIG_UIM_ZEPHYR_TRANSPORT_WORK_BUDGET;
      if (atomic_get(&uim_stop_requested) != 0) break;
      transport_work = uim_config.transport_service(
          uim_runtime, uim_generation, transport_budget, uim_config.context);
      atomic_inc(&uim_transport_dispatches);
      if (transport_work > transport_budget) {
        uim_exit_status = UIM_ERR_INVALID_ARGUMENT;
        break;
      }
      if (atomic_get(&uim_stop_requested) != 0) break;
    }
    if (transport_work != 0U) {
      /* A delivered frame was accepted after this Poll; immediately loop so
       * Core observes it without waiting for an unrelated timer or wake. */
      atomic_inc(&uim_transport_immediate_iterations);
      transport_followup_pending = true;
      timeout = K_NO_WAIT;
    } else if ((poll.flags & UIM_CORE_POLL_IMMEDIATE_WORK) != 0U) {
      atomic_inc(&uim_immediate_work_polls);
      timeout = K_MSEC(1);
    } else {
      uint64_t wake_ns = next_provider_deadline();
      if ((poll.flags & UIM_CORE_POLL_NEXT_WAKE_VALID) != 0U &&
          poll.next_wake.nanoseconds < wake_ns)
        wake_ns = poll.next_wake.nanoseconds;
      if (wake_ns != UINT64_MAX && wake_ns <= now.nanoseconds) {
        timeout = K_NO_WAIT;
      } else if (wake_ns != UINT64_MAX) {
        uint64_t delta_ns = wake_ns - now.nanoseconds;
        uint64_t delta_ms = delta_ns / UINT64_C(1000000) +
                            ((delta_ns % UINT64_C(1000000)) != 0U ? 1U : 0U);
        if (delta_ms > (uint64_t)INT_MAX) delta_ms = (uint64_t)INT_MAX;
        timeout = K_MSEC((int32_t)delta_ms);
      }
    }
    (void)k_sem_take(&uim_owner_wake, timeout);
  }
  {
    k_spinlock_key_t key = k_spin_lock(&uim_owner_gate);
    atomic_set(&uim_stop_requested, 1);
    k_spin_unlock(&uim_owner_gate, key);
  }
  cleanup_owner();
  if (uim_config.stopped != NULL)
    uim_config.stopped(uim_exit_status, uim_config.context);
  k_mutex_lock(&uim_owner_lock, K_FOREVER);
  {
    k_spinlock_key_t key = k_spin_lock(&uim_owner_gate);
    atomic_set(&uim_owner_state, 2);
    k_spin_unlock(&uim_owner_gate, key);
  }
  k_mutex_unlock(&uim_owner_lock);
  k_sem_give(&uim_owner_done);
}

int uim_zephyr_runtime_start(const uim_zephyr_runtime_config_t *config,
                             uint64_t *out_generation) {
  int rc = 0;
  k_spinlock_key_t key;
  if (config == NULL || out_generation == NULL ||
      config->runtime.max_request_bytes > CONFIG_UIM_ZEPHYR_MAX_REQUEST_BYTES ||
      config->runtime.max_result_bytes > CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES ||
      config->transport_work_budget >
          CONFIG_UIM_ZEPHYR_TRANSPORT_WORK_BUDGET)
    return -EINVAL;
  k_mutex_lock(&uim_owner_lock, K_FOREVER);
  key = k_spin_lock(&uim_owner_gate);
  if (atomic_get(&uim_owner_state) != 0) {
    k_spin_unlock(&uim_owner_gate, key);
    rc = -EBUSY;
    goto done;
  }
  if (uim_generation == UINT64_MAX) {
    k_spin_unlock(&uim_owner_gate, key);
    rc = -EOVERFLOW;
    goto done;
  }
  uim_generation++;
  if (uim_generation == 0U) uim_generation = 1U;
  k_spin_unlock(&uim_owner_gate, key);
  uim_config = *config;
  if (uim_config.provider_timeout_ms == 0U) uim_config.provider_timeout_ms = 5000U;
  if (uim_config.runtime.time_domain_id == 0U)
    uim_config.runtime.time_domain_id = 1U;
  uim_config.runtime.epoch_id = uim_generation;
  atomic_clear(&uim_stop_requested);
  atomic_clear(&uim_transport_dispatches);
  atomic_clear(&uim_transport_wakes);
  atomic_clear(&uim_stale_transport_wakes);
  atomic_clear(&uim_rejected_transport_wakes);
  atomic_clear(&uim_transport_immediate_iterations);
  atomic_clear(&uim_transport_followup_polls);
  k_msgq_purge(&uim_completion_queue);
  k_sem_reset(&uim_owner_wake);
  k_sem_reset(&uim_owner_done);
  key = k_spin_lock(&uim_owner_gate);
  atomic_set(&uim_owner_state, 1);
  k_spin_unlock(&uim_owner_gate, key);
  if (k_thread_create(&uim_owner_thread, uim_owner_stack,
                      K_THREAD_STACK_SIZEOF(uim_owner_stack), owner_entry,
                      NULL, NULL, NULL, K_PRIO_PREEMPT(8), 0,
                      K_NO_WAIT) == NULL) {
    key = k_spin_lock(&uim_owner_gate);
    atomic_set(&uim_owner_state, 0);
    k_spin_unlock(&uim_owner_gate, key);
    rc = -EAGAIN;
    goto done;
  }
  *out_generation = uim_generation;
done:
  k_mutex_unlock(&uim_owner_lock);
  return rc;
}

int uim_zephyr_runtime_provider_complete(
    uint64_t generation, const uim_operation_id_v1_t *operation,
    uint32_t outcome, uint32_t result_code, const void *result,
    size_t result_size) {
  completion_message_t message;
  if (generation == 0U || operation == NULL ||
      (result_size != 0U && result == NULL) ||
      result_size > CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES) return -EINVAL;
  memset(&message, 0, sizeof(message));
  message.generation = generation;
  message.received_tick = k_uptime_get_32();
  message.operation = *operation;
  message.outcome = outcome;
  message.result_code = result_code;
  message.result_size = result_size;
  if (result_size != 0U) memcpy(message.result, result, result_size);
  if (k_msgq_put(&uim_completion_queue, &message, K_NO_WAIT) != 0)
    { atomic_inc(&uim_queue_full); return -ENOSPC; }
  k_sem_give(&uim_owner_wake);
  return 0;
}

int uim_zephyr_runtime_wake(uint64_t generation) {
  k_spinlock_key_t key;
  int rc = 0;
  if (generation == 0U) return -EINVAL;
  key = k_spin_lock(&uim_owner_gate);
  if (atomic_get(&uim_owner_state) != 1) {
    rc = -ESHUTDOWN;
  } else if (generation != uim_generation) {
    atomic_inc(&uim_stale_transport_wakes);
    rc = -EINVAL;
  } else if (atomic_get(&uim_stop_requested) != 0) {
    atomic_inc(&uim_rejected_transport_wakes);
    rc = -ESHUTDOWN;
  }
  if (rc == 0) {
    atomic_inc(&uim_transport_wakes);
  }
  k_spin_unlock(&uim_owner_gate, key);
  /* Giving the semaphore may reschedule a higher-priority owner immediately.
   * Do not let that happen while holding the gate the owner acquires on exit. */
  if (rc == 0) k_sem_give(&uim_owner_wake);
  return rc;
}

int uim_zephyr_runtime_request_stop(void) {
  k_spinlock_key_t key = k_spin_lock(&uim_owner_gate);
  if (atomic_get(&uim_owner_state) != 1) {
    k_spin_unlock(&uim_owner_gate, key);
    return -EINVAL;
  }
  atomic_set(&uim_stop_requested, 1);
  k_spin_unlock(&uim_owner_gate, key);
  k_sem_give(&uim_owner_wake);
  return 0;
}

int uim_zephyr_runtime_join(k_timeout_t timeout, uim_status_t *out_status) {
  int rc;
  k_spinlock_key_t key;
  if (out_status == NULL) return -EINVAL;
  rc = k_sem_take(&uim_owner_done, timeout);
  if (rc != 0) return rc;
  rc = k_thread_join(&uim_owner_thread, K_SECONDS(1));
  k_mutex_lock(&uim_owner_lock, K_FOREVER);
  *out_status = uim_exit_status;
  if (rc == 0) {
    key = k_spin_lock(&uim_owner_gate);
    atomic_set(&uim_owner_state,
               (uim_runtime == NULL && uim_core == NULL) ? 0 : 3);
    k_spin_unlock(&uim_owner_gate, key);
  }
  k_mutex_unlock(&uim_owner_lock);
  return rc;
}

void uim_zephyr_runtime_get_stats(uim_zephyr_runtime_stats_t *out_stats) {
  if (out_stats == NULL) return;
  out_stats->provider_timeouts = (uint32_t)atomic_get(&uim_provider_timeouts);
  out_stats->stale_generation_callbacks = (uint32_t)atomic_get(&uim_stale_callbacks);
  out_stats->rejected_completions = (uint32_t)atomic_get(&uim_rejected_completions);
  out_stats->queue_full = (uint32_t)atomic_get(&uim_queue_full);
  out_stats->poll_count = (uint32_t)atomic_get(&uim_poll_count);
  out_stats->immediate_work_polls =
      (uint32_t)atomic_get(&uim_immediate_work_polls);
  out_stats->transport_dispatches =
      (uint32_t)atomic_get(&uim_transport_dispatches);
  out_stats->transport_wakes = (uint32_t)atomic_get(&uim_transport_wakes);
  out_stats->stale_transport_wakes =
      (uint32_t)atomic_get(&uim_stale_transport_wakes);
  out_stats->rejected_transport_wakes =
      (uint32_t)atomic_get(&uim_rejected_transport_wakes);
  out_stats->transport_immediate_iterations =
      (uint32_t)atomic_get(&uim_transport_immediate_iterations);
  out_stats->transport_followup_polls =
      (uint32_t)atomic_get(&uim_transport_followup_polls);
}
