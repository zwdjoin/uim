#ifndef UIM_ZEPHYR_RUNTIME_H
#define UIM_ZEPHYR_RUNTIME_H

#include "uim/core.h"
#include "uim/core_runtime.h"

#include <stddef.h>
#include <stdint.h>
#include <zephyr/kernel.h>

typedef struct uim_zephyr_runtime_config {
  uim_allocator_v1_t allocator;
  uim_core_config_v1_t core;
  uim_core_runtime_config_v1_t runtime;
  uint32_t provider_timeout_ms;
  /* Provider request/cancel/completion callbacks run on the owner thread and
   * must return promptly; asynchronous work reports via provider_complete. */
  void (*started)(uim_core_t *, uim_core_runtime_t *, uint64_t, void *);
  void (*provider_request)(uim_core_runtime_t *,
                           const uim_provider_request_v1_t *, const void *,
                           uint64_t, void *);
  void (*provider_cancel)(const uim_provider_cancel_v1_t *, uint64_t, void *);
  /* Called on the owner thread when a deadline expires while its operation is
   * still in flight and no queued completion resolved it. A queued late reply
   * is marked OUTCOME_UNKNOWN before application but does not also invoke this
   * callback. Neither path means successful completion. */
  void (*provider_timeout)(uim_core_runtime_t *,
                           const uim_operation_id_v1_t *, void *);
  void (*completion)(const uim_completion_view_v1_t *, const void *, void *);
  void (*stopped)(uim_status_t, void *);
  void *context;
} uim_zephyr_runtime_config_t;

typedef struct uim_zephyr_runtime_stats {
  uint32_t provider_timeouts;
  uint32_t stale_generation_callbacks;
  uint32_t rejected_completions;
  uint32_t queue_full;
  uint32_t poll_count;
  uint32_t immediate_work_polls;
} uim_zephyr_runtime_stats_t;

/* Singleton adapter: all Core and Core Runtime calls run on its owner thread. */
int uim_zephyr_runtime_start(const uim_zephyr_runtime_config_t *config,
                             uint64_t *out_generation);
int uim_zephyr_runtime_provider_complete(
    uint64_t generation, const uim_operation_id_v1_t *operation,
    uint32_t outcome, uint32_t result_code, const void *result,
    size_t result_size);
int uim_zephyr_runtime_request_stop(void);
int uim_zephyr_runtime_join(k_timeout_t timeout, uim_status_t *out_status);
void uim_zephyr_runtime_get_stats(uim_zephyr_runtime_stats_t *out_stats);

#endif
