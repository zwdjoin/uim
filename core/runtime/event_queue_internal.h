#ifndef UIM_CORE_EVENT_QUEUE_INTERNAL_H
#define UIM_CORE_EVENT_QUEUE_INTERNAL_H
#include "uim/core.h"
typedef struct uim_event_queue uim_event_queue_t;
typedef enum uim_event_queue_status {
  UIM_EVENT_QUEUE_OK,
  UIM_EVENT_QUEUE_EMPTY,
  UIM_EVENT_QUEUE_FULL,
  UIM_EVENT_QUEUE_INVALID,
  UIM_EVENT_QUEUE_TOO_LARGE,
  UIM_EVENT_QUEUE_TOO_SMALL,
  UIM_EVENT_QUEUE_EXHAUSTED,
  UIM_EVENT_QUEUE_BUDGET_EXCEEDED,
  UIM_EVENT_QUEUE_NO_MEMORY,
  UIM_EVENT_QUEUE_OVERFLOW,
  UIM_EVENT_QUEUE_BUSY,
  UIM_EVENT_QUEUE_INTERNAL
} uim_event_queue_status_t;
typedef struct uim_event_view {
  uint32_t type;
  uint64_t sequence;
  size_t payload_size;
} uim_event_view_t;
/* Private externally serialized FIFO. Payloads are copied bytes. All pointers
   must designate live, nonoverlapping storage; no concurrent lifecycle access.
   open clears output on failure: never pass an existing queue as output.
   nonempty pop requires view and required-size outputs; EMPTY clears any
   non-NULL outputs, TOO_SMALL
   describes but retains the head. Invalid calls leave outputs unchanged.
   Sequence exhaustion takes precedence over FULL. stop does not drain queues.
 */
uim_event_queue_status_t uim_event_queue_open(uim_core_t *, size_t, size_t,
                                              uim_event_queue_t **);
int uim_event_queue_belongs_to(const uim_event_queue_t *, const uim_core_t *);
/* Returns nonzero on success and writes whether the queue contains an item. */
int uim_event_queue_has_items(const uim_event_queue_t *, int *out_has_items);
uim_event_queue_status_t uim_event_queue_peek(const uim_event_queue_t *,
                                              uim_event_view_t *, void *,
                                              size_t, size_t *);
uim_event_queue_status_t
uim_event_queue_preflight_close(const uim_event_queue_t *);
uim_event_queue_status_t uim_event_queue_push(uim_event_queue_t *, uint32_t,
                                              const void *, size_t);
uim_event_queue_status_t uim_event_queue_pop(uim_event_queue_t *,
                                             uim_event_view_t *, void *, size_t,
                                             size_t *);
uim_event_queue_status_t uim_event_queue_close(uim_event_queue_t **);
#ifdef UIM_EVENT_QUEUE_TESTING
/* Separately compiled tests only; advance an empty, nonexhausted queue. */
/* Inspect checked queue layout to exercise the separate pool-overhead bound. */
int uim_event_queue_test_layout(size_t, size_t, size_t *);
int uim_event_queue_test_sequence(uim_event_queue_t *, uint64_t);
#endif
#endif
