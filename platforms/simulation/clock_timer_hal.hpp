#ifndef UIM_SIMULATION_CLOCK_TIMER_HAL_HPP
#define UIM_SIMULATION_CLOCK_TIMER_HAL_HPP

#include "event_scheduler.hpp"
#include "virtual_clock.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace uim::platforms::simulation {

enum class ClockTimerStatus {
  Ok,
  Full,
  PastDeadline,
  SequenceExhausted,
  DeltaExhausted,
  GenerationExhausted,
  StaleEvent,
  InvalidArgument,
  NotFound,
  Internal,
};

struct WakeToken {
  std::uint32_t slot_index;
  std::uint32_t generation;
};

class SimulationClockTimerHal final {
 public:
  // The HAL borrows both objects; they must outlive this adapter. Each
  // owner_key identifies one host for this adapter's entire lifetime and must
  // not be reassigned to another host.
  SimulationClockTimerHal(uim::sim::VirtualClock& clock,
                          uim::sim::EventScheduler& scheduler,
                          std::size_t max_hosts);
  SimulationClockTimerHal(const SimulationClockTimerHal&) = delete;
  SimulationClockTimerHal& operator=(const SimulationClockTimerHal&) = delete;
  SimulationClockTimerHal(SimulationClockTimerHal&&) = delete;
  SimulationClockTimerHal& operator=(SimulationClockTimerHal&&) = delete;
  ~SimulationClockTimerHal() noexcept;

  [[nodiscard]] std::uint64_t now_ns() const noexcept;
  [[nodiscard]] ClockTimerStatus arm_wake(std::uint64_t deadline_ns,
                                          std::uint64_t owner_key,
                                          WakeToken* out_token) noexcept;
  [[nodiscard]] ClockTimerStatus disarm_wake(
      std::uint64_t owner_key) noexcept;
  [[nodiscard]] ClockTimerStatus consume_wake_event(
      std::uint64_t event_key, std::uint64_t* out_owner_key) noexcept;
  [[nodiscard]] std::uint64_t owned_storage_bytes() const noexcept;

 private:
  friend class SimulationClockTimerHalTestAccess;
  enum class SlotState { Free, Idle, Armed, Faulted };
  struct Slot {
    std::uint64_t owner_key = 0;
    uim::sim::EventToken scheduler_token{};
    std::uint32_t generation = 0;
    SlotState state = SlotState::Free;
  };

  [[nodiscard]] std::size_t find_owner(std::uint64_t owner_key) const noexcept;
  [[nodiscard]] std::size_t find_free() const noexcept;
  [[nodiscard]] static std::uint64_t encode_event_key(
      std::size_t slot_index, std::uint32_t generation) noexcept;
  [[nodiscard]] static ClockTimerStatus map_status(
      uim::sim::SchedulerStatus status) noexcept;
  void disarm_all() noexcept;

  uim::sim::VirtualClock& clock_;
  uim::sim::EventScheduler& scheduler_;
  std::vector<Slot> slots_;
};

}  // namespace uim::platforms::simulation

#endif  // UIM_SIMULATION_CLOCK_TIMER_HAL_HPP
