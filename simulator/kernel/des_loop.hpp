#ifndef UIM_SIM_DES_LOOP_HPP
#define UIM_SIM_DES_LOOP_HPP

#include "event_scheduler.hpp"
#include "virtual_clock.hpp"

#include <cstddef>
#include <cstdint>

namespace uim::sim {

enum class DispatchStatus {
  Ok,
  Failed,
};

using EventDispatcher = DispatchStatus (*)(std::uint64_t event_key,
                                            void* context) noexcept;
/* Called between complete timestamp batches. The callback may adjust the
   current run horizon up to safe_end_ns; false interrupts without consuming
   the next event. A null callback preserves the ordinary run_until path. */
using RunBoundary = bool (*)(std::uint64_t now_ns,
                             std::uint64_t next_event_ns,
                             std::uint64_t original_end_ns,
                             std::uint64_t safe_end_ns,
                             bool safe_end_is_scenario_event,
                             std::uint64_t* active_end_ns,
                             void* context) noexcept;

enum class DesStatus {
  Ok,
  InvalidArgument,
  ClockRegression,
  BudgetExhausted,
  StaleEvent,
  DispatchFailed,
  Interrupted,
  ReentrantCall,
  Internal,
};

struct RunResult {
  DesStatus status;
  std::size_t events_dispatched;
};

class DesLoop final {
 public:
  DesLoop(std::uint64_t initial_time_ns, std::size_t event_capacity);
  DesLoop(const DesLoop&) = delete;
  DesLoop& operator=(const DesLoop&) = delete;
  DesLoop(DesLoop&&) = delete;
  DesLoop& operator=(DesLoop&&) = delete;

  [[nodiscard]] VirtualClock& clock() noexcept { return clock_; }
  [[nodiscard]] const VirtualClock& clock() const noexcept { return clock_; }
  [[nodiscard]] EventScheduler& scheduler() noexcept { return scheduler_; }
  [[nodiscard]] const EventScheduler& scheduler() const noexcept {
    return scheduler_;
  }

  [[nodiscard]] RunResult run_until(std::uint64_t end_ns,
                                    std::size_t max_events,
                                    EventDispatcher dispatcher,
                                    void* context,
                                    RunBoundary boundary = nullptr,
                                    void* boundary_context = nullptr,
                                    std::uint64_t safe_end_ns = 0,
                                    bool safe_end_is_scenario_event = false) noexcept;
  [[nodiscard]] std::uint64_t owned_storage_bytes() const noexcept;

 private:
  VirtualClock clock_;
  EventScheduler scheduler_;
  bool running_ = false;
};

}  // namespace uim::sim

#endif  // UIM_SIM_DES_LOOP_HPP
