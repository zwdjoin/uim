#ifndef UIM_CORE_PROVIDER_SOURCE_INTERNAL_H
#define UIM_CORE_PROVIDER_SOURCE_INTERNAL_H

#include "handle_internal.h"
#include "operation_internal.h"
#include "timer_internal.h"
#include "uim/core_runtime.h"

typedef struct uim_provider_source_manager uim_provider_source_manager_t;
typedef struct uim_provider_source_trigger {
  size_t slot;
  uint64_t generation;
  uint64_t due_ns;
  uint64_t order;
} uim_provider_source_trigger_t;

typedef enum uim_provider_source_status {
  UIM_PROVIDER_SOURCE_OK,
  UIM_PROVIDER_SOURCE_INVALID,
  UIM_PROVIDER_SOURCE_BUSY,
  UIM_PROVIDER_SOURCE_EXHAUSTED,
  UIM_PROVIDER_SOURCE_BUDGET,
  UIM_PROVIDER_SOURCE_NO_MEMORY,
  UIM_PROVIDER_SOURCE_CONFIG_MISMATCH,
  UIM_PROVIDER_SOURCE_ABI_MISMATCH,
  UIM_PROVIDER_SOURCE_INTERNAL
} uim_provider_source_status_t;

uim_provider_source_status_t
uim_provider_source_open(uim_core_t *, uim_handle_registry_t *,
                         uim_timer_manager_t *, uim_event_queue_t *,
                         uim_operation_manager_t *, size_t, size_t, size_t,
                         uint64_t, uint64_t, uim_provider_source_manager_t **);
int uim_provider_source_belongs_to(const uim_provider_source_manager_t *,
                                   const uim_core_t *);
int uim_provider_source_is_faulted(const uim_provider_source_manager_t *);
uim_provider_source_status_t
uim_provider_source_preflight_close(const uim_provider_source_manager_t *);
uim_provider_source_status_t
uim_provider_source_close(uim_provider_source_manager_t **);
uim_provider_source_status_t
uim_provider_source_start(uim_provider_source_manager_t *,
                          const uim_periodic_source_config_v1_t *, int, int,
                          uint64_t, uim_periodic_source_id_v1_t *);
uim_provider_source_status_t
uim_provider_source_stop(uim_provider_source_manager_t *,
                         const uim_periodic_source_id_v1_t *);
uim_provider_source_status_t
uim_provider_source_status(const uim_provider_source_manager_t *,
                           const uim_periodic_source_id_v1_t *,
                           uim_periodic_source_view_v1_t *);
uim_provider_source_status_t
uim_provider_source_release(uim_provider_source_manager_t *,
                            const uim_periodic_source_id_v1_t *);
int uim_provider_source_has_armed(const uim_provider_source_manager_t *);
int uim_provider_source_capture_events(uim_provider_source_manager_t *,
                                       size_t *);
int uim_provider_source_event_is_internal(const uim_provider_source_manager_t *,
                                          const uim_event_view_t *);
int uim_provider_source_process(uim_provider_source_manager_t *, uint64_t *,
                                uint64_t, size_t *, int *, int);
void uim_provider_source_completion_consumed(uim_provider_source_manager_t *,
                                             uim_operation_handle_t, uint32_t,
                                             uint64_t);

#endif
