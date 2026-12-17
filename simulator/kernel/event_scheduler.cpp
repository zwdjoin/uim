#include "event_scheduler.hpp"

#include <limits>

namespace uim::sim {

EventScheduler::EventScheduler(VirtualClock& clock, std::size_t capacity)
    : clock_(clock), heap_(capacity) {}

std::uint64_t EventScheduler::backing_storage_bytes() const noexcept {
  return heap_.backing_storage_bytes();
}

SchedulerStatus EventScheduler::schedule(std::uint64_t time_ns,
                                         std::int32_t priority,
                                         std::uint64_t event_key,
                                         EventToken* out_token) noexcept {
  if (out_token == nullptr) {
    return SchedulerStatus::InvalidArgument;
  }
  std::uint64_t delta_cycle = 0;
  SchedulerStatus status = assign_delta(time_ns, &delta_cycle);
  if (status != SchedulerStatus::Ok) {
    return status;
  }
  std::uint64_t sequence = 0;
  if (!take_sequence(&sequence)) {
    return SchedulerStatus::SequenceExhausted;
  }

  EventToken token{};
  const HeapStatus heap_status = heap_.schedule(
      EventOrderKey{time_ns, delta_cycle, priority, sequence}, event_key, &token);
  status = map_heap_status(heap_status);
  if (status != SchedulerStatus::Ok) {
    return status;
  }
  commit_sequence(sequence);
  *out_token = token;
  return SchedulerStatus::Ok;
}

SchedulerStatus EventScheduler::reschedule(EventToken token,
                                            std::uint64_t time_ns,
                                            std::int32_t priority,
                                            std::uint64_t event_key) noexcept {
  std::uint64_t delta_cycle = 0;
  SchedulerStatus status = assign_delta(time_ns, &delta_cycle);
  if (status != SchedulerStatus::Ok) {
    return status;
  }
  std::uint64_t sequence = 0;
  if (!take_sequence(&sequence)) {
    return SchedulerStatus::SequenceExhausted;
  }

  status = map_heap_status(heap_.reschedule(
      token, EventOrderKey{time_ns, delta_cycle, priority, sequence}, event_key));
  if (status == SchedulerStatus::Ok) {
    commit_sequence(sequence);
  }
  return status;
}

SchedulerStatus EventScheduler::cancel(EventToken token) noexcept {
  return map_heap_status(heap_.cancel(token));
}

SchedulerStatus EventScheduler::next_deadline(
    std::uint64_t* out_deadline_ns) const noexcept {
  if (out_deadline_ns == nullptr) {
    return SchedulerStatus::InvalidArgument;
  }
  IndexedEvent event{};
  const HeapStatus status = heap_.peek(&event);
  if (status != HeapStatus::Ok) {
    return map_heap_status(status);
  }
  *out_deadline_ns = event.order_key.time_ns;
  return SchedulerStatus::Ok;
}

SchedulerStatus EventScheduler::pop_next_due(IndexedEvent* out_event) noexcept {
  if (out_event == nullptr) {
    return SchedulerStatus::InvalidArgument;
  }
  IndexedEvent event{};
  HeapStatus heap_status = heap_.peek(&event);
  if (heap_status != HeapStatus::Ok) {
    return map_heap_status(heap_status);
  }
  if (event.order_key.time_ns > clock_.now_ns()) {
    return SchedulerStatus::NotDue;
  }
  heap_status = heap_.pop(&event);
  const SchedulerStatus status = map_heap_status(heap_status);
  if (status != SchedulerStatus::Ok) {
    return status;
  }
  if (!has_processed_timestamp_ ||
      event.order_key.time_ns > processed_time_ns_) {
    has_processed_timestamp_ = true;
    processed_time_ns_ = event.order_key.time_ns;
    last_processed_delta_ = event.order_key.delta_cycle;
  } else if (event.order_key.time_ns == processed_time_ns_ &&
             event.order_key.delta_cycle > last_processed_delta_) {
    last_processed_delta_ = event.order_key.delta_cycle;
  }
  *out_event = event;
  return SchedulerStatus::Ok;
}

SchedulerStatus EventScheduler::assign_delta(std::uint64_t time_ns,
                                             std::uint64_t* out_delta) const noexcept {
  const std::uint64_t now_ns = clock_.now_ns();
  if (time_ns < now_ns) {
    return SchedulerStatus::PastDeadline;
  }
  if (time_ns > now_ns || !has_processed_timestamp_ ||
      processed_time_ns_ != now_ns) {
    *out_delta = 0;
    return SchedulerStatus::Ok;
  }
  if (last_processed_delta_ == std::numeric_limits<std::uint64_t>::max()) {
    return SchedulerStatus::DeltaExhausted;
  }
  *out_delta = last_processed_delta_ + 1;
  return SchedulerStatus::Ok;
}

bool EventScheduler::take_sequence(std::uint64_t* out_sequence) noexcept {
  if (sequence_exhausted_) {
    return false;
  }
  *out_sequence = next_sequence_;
  return true;
}

void EventScheduler::commit_sequence(std::uint64_t sequence) noexcept {
  if (sequence == std::numeric_limits<std::uint64_t>::max()) {
    sequence_exhausted_ = true;
  } else {
    next_sequence_ = sequence + 1;
  }
}

SchedulerStatus EventScheduler::map_heap_status(HeapStatus status) noexcept {
  switch (status) {
    case HeapStatus::Ok: return SchedulerStatus::Ok;
    case HeapStatus::Empty: return SchedulerStatus::Empty;
    case HeapStatus::Full: return SchedulerStatus::Full;
    case HeapStatus::GenerationExhausted:
      return SchedulerStatus::GenerationExhausted;
    case HeapStatus::InvalidHandle: return SchedulerStatus::InvalidHandle;
    case HeapStatus::InvalidArgument: return SchedulerStatus::InvalidArgument;
  }
  return SchedulerStatus::InvalidArgument;
}

}  // namespace uim::sim
