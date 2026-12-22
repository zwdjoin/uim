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
                             void* context, RunBoundary boundary,
                             void* boundary_context,
                             std::uint64_t safe_end_ns,
                             bool safe_end_is_scenario_event) noexcept {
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
  if (boundary != nullptr && safe_end_ns != 0U && safe_end_ns < end_ns) {
    result.status = DesStatus::InvalidArgument;
    return result;
  }

  running_ = true;
  const std::uint64_t original_end_ns = end_ns;
  if (safe_end_ns == 0U) safe_end_ns = end_ns;
  std::uint64_t active_end_ns = end_ns;
  while (true) {
    std::uint64_t deadline_ns = 0;
    const SchedulerStatus deadline_status =
        scheduler_.next_deadline(&deadline_ns);
    if (deadline_status == SchedulerStatus::Empty ||
        (deadline_status == SchedulerStatus::Ok && deadline_ns > active_end_ns)) {
      if (boundary != nullptr) {
        if (!boundary(clock_.now_ns(), deadline_status == SchedulerStatus::Ok
                          ? deadline_ns : UINT64_MAX,
                      original_end_ns, safe_end_ns, safe_end_is_scenario_event,
                      &active_end_ns,
                      boundary_context)) {
          result.status = DesStatus::Interrupted;
          running_ = false;
          return result;
        }
        if (active_end_ns < clock_.now_ns()) {
          result.status = DesStatus::ClockRegression;
          running_ = false;
          return result;
        }
        if (active_end_ns > safe_end_ns) {
          result.status = DesStatus::InvalidArgument;
          running_ = false;
          return result;
        }
        /* A control boundary may extend the horizon so that the event which
           was just beyond the old horizon becomes due. Re-check that event
           before advancing the clock to the new horizon; otherwise it would
           be stranded in the virtual past. */
        if (deadline_status == SchedulerStatus::Ok &&
            deadline_ns <= active_end_ns)
          continue;
        if (active_end_ns == clock_.now_ns()) {
          running_ = false;
          return result;
        }
      }
      if (clock_.advance_to(active_end_ns) != ClockStatus::Ok) {
        result.status = DesStatus::Internal;
        running_ = false;
        return result;
      }
      if (boundary != nullptr) {
        if (!boundary(clock_.now_ns(), deadline_status == SchedulerStatus::Ok
                          ? deadline_ns : UINT64_MAX,
                      original_end_ns, safe_end_ns, safe_end_is_scenario_event,
                      &active_end_ns,
                      boundary_context)) {
          result.status = DesStatus::Interrupted;
          running_ = false;
          return result;
        }
        if (active_end_ns < clock_.now_ns()) {
          result.status = DesStatus::ClockRegression;
          running_ = false;
          return result;
        }
        if (active_end_ns > safe_end_ns) {
          result.status = DesStatus::InvalidArgument;
          running_ = false;
          return result;
        }
        if (active_end_ns != clock_.now_ns()) continue;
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
    if (boundary != nullptr && deadline_ns > now_ns) {
      if (!boundary(now_ns, deadline_ns, original_end_ns, safe_end_ns,
                    safe_end_is_scenario_event,
                    &active_end_ns,
                    boundary_context)) {
        result.status = DesStatus::Interrupted;
        running_ = false;
        return result;
      }
      if (active_end_ns < now_ns) {
        result.status = DesStatus::ClockRegression;
        running_ = false;
        return result;
      }
      if (active_end_ns > safe_end_ns) {
        result.status = DesStatus::InvalidArgument;
        running_ = false;
        return result;
      }
      if (deadline_ns > active_end_ns) continue;
    }
    if (deadline_ns < now_ns) {
      result.status = DesStatus::StaleEvent;
      running_ = false;
      return result;
    }
    if (deadline_ns > active_end_ns) continue;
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
