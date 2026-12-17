#include "des_loop.hpp"

namespace uim::sim {

DesLoop::DesLoop(std::uint64_t initial_time_ns, std::size_t event_capacity)
    : clock_(initial_time_ns), scheduler_(clock_, event_capacity) {}

std::uint64_t DesLoop::owned_storage_bytes() const noexcept {
  return static_cast<std::uint64_t>(sizeof(*this)) +
         scheduler_.backing_storage_bytes();
}

RunResult DesLoop::run_until(std::uint64_t end_ns, std::size_t max_events,
                             EventDispatcher dispatcher,
                             void* context) noexcept {
  RunResult result{DesStatus::Ok, 0};
  if (dispatcher == nullptr) {
    result.status = DesStatus::InvalidArgument;
    return result;
  }
  if (running_) {
    result.status = DesStatus::ReentrantCall;
    return result;
  }
  if (end_ns < clock_.now_ns()) {
    result.status = DesStatus::ClockRegression;
    return result;
  }

  running_ = true;
  while (true) {
    std::uint64_t deadline_ns = 0;
    const SchedulerStatus deadline_status =
        scheduler_.next_deadline(&deadline_ns);
    if (deadline_status == SchedulerStatus::Empty ||
        (deadline_status == SchedulerStatus::Ok && deadline_ns > end_ns)) {
      if (clock_.advance_to(end_ns) != ClockStatus::Ok) {
        result.status = DesStatus::Internal;
      }
      running_ = false;
      return result;
    }
    if (deadline_status != SchedulerStatus::Ok) {
      result.status = DesStatus::Internal;
      running_ = false;
      return result;
    }

    const std::uint64_t now_ns = clock_.now_ns();
    if (deadline_ns < now_ns) {
      result.status = DesStatus::StaleEvent;
      running_ = false;
      return result;
    }
    if (result.events_dispatched >= max_events) {
      result.status = DesStatus::BudgetExhausted;
      running_ = false;
      return result;
    }
    if (clock_.advance_to(deadline_ns) != ClockStatus::Ok) {
      result.status = DesStatus::Internal;
      running_ = false;
      return result;
    }

    IndexedEvent event{};
    const SchedulerStatus pop_status = scheduler_.pop_next_due(&event);
    if (pop_status != SchedulerStatus::Ok) {
      result.status = DesStatus::Internal;
      running_ = false;
      return result;
    }

    ++result.events_dispatched;
    if (dispatcher(event.event_key, context) != DispatchStatus::Ok) {
      result.status = DesStatus::DispatchFailed;
      running_ = false;
      return result;
    }
  }
}

}  // namespace uim::sim
