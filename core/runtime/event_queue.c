#include "event_queue_internal.h"
#include "memory_internal.h"
#include <string.h>

struct uim_event_queue {
  uim_pool_t *pool;
  size_t capacity, max_payload, slots_offset, stride;
  size_t head, tail, count;
  uint64_t next_sequence;
  int exhausted;
};
static int add_size(size_t a, size_t b, size_t *out) {
  if (b > SIZE_MAX - a)
    return 0;
  *out = a + b;
  return 1;
}
static int round_size(size_t a, size_t align, size_t *out) {
  size_t rem = a % align;
  return add_size(a, rem == 0U ? 0U : align - rem, out);
}
static uim_event_queue_status_t pool_status(uim_status_t s) {
  switch (s) {
  case UIM_OK:
    return UIM_EVENT_QUEUE_OK;
  case UIM_ERR_BUDGET_EXCEEDED:
    return UIM_EVENT_QUEUE_BUDGET_EXCEEDED;
  case UIM_ERR_OUT_OF_MEMORY:
    return UIM_EVENT_QUEUE_NO_MEMORY;
  case UIM_ERR_INVALID_ARGUMENT:
    return UIM_EVENT_QUEUE_OVERFLOW;
  case UIM_ERR_INVALID_STATE:
    return UIM_EVENT_QUEUE_INVALID;
  case UIM_ERR_BUSY:
    return UIM_EVENT_QUEUE_BUSY;
  default:
    return UIM_EVENT_QUEUE_INTERNAL;
  }
}
static int make_layout(size_t capacity, size_t max_payload, size_t *offset,
                       size_t *stride, size_t *total) {
  return capacity != 0U &&
         round_size(sizeof(uim_event_queue_t), _Alignof(max_align_t), offset) &&
         add_size(sizeof(uim_event_view_t), max_payload, stride) &&
         round_size(*stride, _Alignof(max_align_t), stride) &&
         capacity <= SIZE_MAX / *stride &&
         add_size(*offset, capacity * *stride, total);
}
uim_event_queue_status_t uim_event_queue_open(uim_core_t *owner,
                                              size_t capacity,
                                              size_t max_payload,
                                              uim_event_queue_t **out) {
  size_t offset, stride, total;
  uim_pool_config_t config;
  uim_pool_t *pool = NULL;
  void *object = NULL;
  uim_status_t s;
  uim_event_queue_t *q;
  if (out == NULL)
    return UIM_EVENT_QUEUE_INVALID;
  *out = NULL;
  if (owner == NULL || capacity == 0U)
    return UIM_EVENT_QUEUE_INVALID;
  if (!make_layout(capacity, max_payload, &offset, &stride, &total))
    return UIM_EVENT_QUEUE_OVERFLOW;
  config.capacity = 1U;
  config.object_size = total;
  config.alignment = _Alignof(max_align_t);
  s = uim_pool_open(owner, &config, &pool);
  if (s != UIM_OK)
    return pool_status(s);
  s = uim_pool_take(pool, &object);
  if (s != UIM_OK) {
    (void)uim_pool_close(&pool);
    return pool_status(s);
  }
  q = object;
  q->pool = pool;
  q->capacity = capacity;
  q->max_payload = max_payload;
  q->slots_offset = offset;
  q->stride = stride;
  q->next_sequence = UINT64_C(1);
  *out = q;
  return UIM_EVENT_QUEUE_OK;
}
int uim_event_queue_belongs_to(const uim_event_queue_t *q,
                               const uim_core_t *owner) {
  return q != NULL && owner != NULL && uim_pool_belongs_to(q->pool, owner);
}
int uim_event_queue_has_items(const uim_event_queue_t *q, int *out_has_items) {
  if (q == NULL || out_has_items == NULL)
    return 0;
  *out_has_items = q->count != 0U;
  return 1;
}
uim_event_queue_status_t
uim_event_queue_preflight_close(const uim_event_queue_t *q) {
  if (q == NULL)
    return UIM_EVENT_QUEUE_INVALID;
  return q->count == 0U ? UIM_EVENT_QUEUE_OK : UIM_EVENT_QUEUE_BUSY;
}
static unsigned char *slot(uim_event_queue_t *q, size_t index) {
  return (unsigned char *)q + q->slots_offset + index * q->stride;
}
static size_t advance(size_t index, size_t capacity) {
  return index == capacity - 1U ? 0U : index + 1U;
}
uim_event_queue_status_t uim_event_queue_push(uim_event_queue_t *q,
                                              uint32_t type,
                                              const void *payload,
                                              size_t size) {
  uim_event_view_t view;
  unsigned char *target;
  if (q == NULL || (size != 0U && payload == NULL))
    return UIM_EVENT_QUEUE_INVALID;
  if (size > q->max_payload)
    return UIM_EVENT_QUEUE_TOO_LARGE;
  if (q->exhausted)
    return UIM_EVENT_QUEUE_EXHAUSTED;
  if (q->count == q->capacity)
    return UIM_EVENT_QUEUE_FULL;
  memset(&view, 0, sizeof(view));
  view.type = type;
  view.sequence = q->next_sequence;
  view.payload_size = size;
  target = slot(q, q->tail);
  memcpy(target, &view, sizeof(view));
  if (size != 0U)
    memcpy(target + sizeof(view), payload, size);
  q->tail = advance(q->tail, q->capacity);
  ++q->count;
  if (q->next_sequence == UINT64_MAX)
    q->exhausted = 1;
  else
    ++q->next_sequence;
  return UIM_EVENT_QUEUE_OK;
}
uim_event_queue_status_t uim_event_queue_pop(uim_event_queue_t *q,
                                             uim_event_view_t *view,
                                             void *buffer, size_t size,
                                             size_t *required) {
  uim_event_view_t head;
  unsigned char *source;
  if (q == NULL || (buffer == NULL && size != 0U))
    return UIM_EVENT_QUEUE_INVALID;
  if (q->count == 0U) {
    if (view != NULL)
      memset(view, 0, sizeof(*view));
    if (required != NULL)
      *required = 0U;
    return UIM_EVENT_QUEUE_EMPTY;
  }
  if (view == NULL || required == NULL)
    return UIM_EVENT_QUEUE_INVALID;
  source = slot(q, q->head);
  memcpy(&head, source, sizeof(head));
  *view = head;
  *required = head.payload_size;
  if (size < head.payload_size)
    return UIM_EVENT_QUEUE_TOO_SMALL;
  if (head.payload_size != 0U)
    memcpy(buffer, source + sizeof(head), head.payload_size);
  memset(source, 0, q->stride);
  q->head = advance(q->head, q->capacity);
  --q->count;
  return UIM_EVENT_QUEUE_OK;
}
uim_event_queue_status_t uim_event_queue_peek(const uim_event_queue_t *q,
                                              uim_event_view_t *view,
                                              void *buffer, size_t size,
                                              size_t *required) {
  uim_event_view_t head;
  const unsigned char *source;
  if (q == NULL || view == NULL || required == NULL ||
      (buffer == NULL && size != 0U))
    return UIM_EVENT_QUEUE_INVALID;
  if (q->count == 0U)
    return UIM_EVENT_QUEUE_EMPTY;
  source = (const unsigned char *)q + q->slots_offset + q->head * q->stride;
  memcpy(&head, source, sizeof(head));
  *view = head;
  *required = head.payload_size;
  if (size < head.payload_size)
    return UIM_EVENT_QUEUE_TOO_SMALL;
  if (head.payload_size != 0U)
    memcpy(buffer, source + sizeof(head), head.payload_size);
  return UIM_EVENT_QUEUE_OK;
}
uim_event_queue_status_t uim_event_queue_close(uim_event_queue_t **inout) {
  uim_event_queue_t *q;
  uim_pool_t *pool;
  void *object;
  uim_status_t s;
  if (inout == NULL)
    return UIM_EVENT_QUEUE_INVALID;
  q = *inout;
  if (q == NULL)
    return UIM_EVENT_QUEUE_OK;
  if (q->count != 0U)
    return UIM_EVENT_QUEUE_BUSY;
  pool = q->pool;
  object = q;
  s = uim_pool_release(pool, &object);
  if (s != UIM_OK)
    return pool_status(s);
  *inout = NULL;
  return pool_status(uim_pool_close(&pool));
}
#ifdef UIM_EVENT_QUEUE_TESTING
int uim_event_queue_test_layout(size_t capacity, size_t payload,
                                size_t *total) {
  size_t offset, stride;
  return make_layout(capacity, payload, &offset, &stride, total);
}
int uim_event_queue_test_sequence(uim_event_queue_t *q, uint64_t sequence) {
  if (q == NULL || q->count != 0U || q->exhausted ||
      sequence < q->next_sequence)
    return 0;
  q->next_sequence = sequence;
  return 1;
}
#endif
