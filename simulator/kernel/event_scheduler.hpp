#ifndef UIM_SIM_EVENT_SCHEDULER_HPP
#define UIM_SIM_EVENT_SCHEDULER_HPP

#include "indexed_event_heap.hpp"
#include "virtual_clock.hpp"

#include <cstddef>
#include <cstdint>

namespace uim::sim {

enum class SchedulerStatus {
  Ok,
  Empty,
  NotDue,
  PastDeadline,
  DeltaExhausted,
  SequenceExhausted,
  Full,
  GenerationExhausted,
  InvalidHandle,
  InvalidArgument,
};

class EventSchedulerTestAccess;

class EventScheduler final {
 public:
  // All timestamps must be from the borrowed clock's single domain/epoch.
  // This is a caller precondition; scalar nanoseconds carry no epoch tag.
  EventScheduler(VirtualClock& clock, std::size_t capacity);
  EventScheduler(const EventScheduler&) = delete;
  EventScheduler& operator=(const EventScheduler&) = delete;
  EventScheduler(EventScheduler&&) = delete;
  EventScheduler& operator=(EventScheduler&&) = delete;

  [[nodiscard]] SchedulerStatus schedule(std::uint64_t time_ns,
                                         std::int32_t priority,
                                         std::uint64_t event_key,
                                         EventToken* out_token) noexcept;
  [[nodiscard]] SchedulerStatus reschedule(EventToken token,
                                           std::uint64_t time_ns,
                                           std::int32_t priority,
                                           std::uint64_t event_key) noexcept;
  [[nodiscard]] SchedulerStatus cancel(EventToken token) noexcept;
  [[nodiscard]] SchedulerStatus next_deadline(
      std::uint64_t* out_deadline_ns) const noexcept;
  [[nodiscard]] SchedulerStatus pop_next_due(
      IndexedEvent* out_event) noexcept;
  [[nodiscard]] std::size_t size() const noexcept { return heap_.size(); }
  [[nodiscard]] std::uint64_t backing_storage_bytes() const noexcept;

 private:
  [[nodiscard]] SchedulerStatus assign_delta(std::uint64_t time_ns,
                                             std::uint64_t* out_delta) const noexcept;
  [[nodiscard]] bool take_sequence(std::uint64_t* out_sequence) noexcept;
  void commit_sequence(std::uint64_t sequence) noexcept;
  [[nodiscard]] static SchedulerStatus map_heap_status(
      HeapStatus status) noexcept;

  VirtualClock& clock_;
  IndexedEventHeap heap_;
  std::uint64_t next_sequence_ = 1;
  bool sequence_exhausted_ = false;
  bool has_processed_timestamp_ = false;
  std::uint64_t processed_time_ns_ = 0;
  std::uint64_t last_processed_delta_ = 0;

  friend class EventSchedulerTestAccess;
};

}  // namespace uim::sim

#endif  // UIM_SIM_EVENT_SCHEDULER_HPP
