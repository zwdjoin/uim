#ifndef UIM_SIMULATION_RUNTIME_SESSION_HPP
#define UIM_SIMULATION_RUNTIME_SESSION_HPP

#include "runtime_host.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace uim::sim {
class DesLoop;
enum class DispatchStatus;
}

namespace uim::platforms::simulation {

enum class RuntimeSessionStatus {
  Ok,
  InvalidArgument,
  InvalidState,
  Capacity,
  Busy,
  ClockRegression,
  EventBudgetExhausted,
  DispatchError,
  HostError,
};

struct RuntimeSessionConfig {
  std::size_t device_count = 1;
  std::uint64_t initial_time_ns = 0;
  std::uint64_t time_domain_id = 1;
  std::uint64_t epoch_id = 1;
  std::uint64_t period_ns = 10;
  std::int32_t initial_milli_celsius = 20000;
  std::int32_t step_milli_celsius = 250;
  std::size_t sample_capacity_per_device = 1024;
  std::size_t max_events_per_run = 1000000;
  std::uint64_t allocator_budget_bytes = UINT64_C(1) << 20;
};

struct RuntimeSessionStats {
  std::size_t configured_devices = 0;
  std::size_t cores_created = 0;
  std::size_t cores_started = 0;
  std::size_t cores_closed = 0;
  std::uint64_t events_dispatched = 0;
  std::uint64_t provider_requests = 0;
  std::uint64_t provider_responses = 0;
  std::uint64_t completions_consumed = 0;
  std::uint64_t samples_produced = 0;
  std::uint64_t core_allocator_current_bytes = 0;
  std::uint64_t sum_core_allocator_peak_bytes = 0;
};

/* Owns one DES clock/scheduler, its HAL, and a bounded set of real Core hosts. */
class SimulationRuntimeSession final {
public:
  SimulationRuntimeSession() noexcept;
  SimulationRuntimeSession(const SimulationRuntimeSession &) = delete;
  SimulationRuntimeSession &operator=(const SimulationRuntimeSession &) = delete;
  SimulationRuntimeSession(SimulationRuntimeSession &&) = delete;
  SimulationRuntimeSession &operator=(SimulationRuntimeSession &&) = delete;
  ~SimulationRuntimeSession() noexcept;

  [[nodiscard]] RuntimeSessionStatus open(const RuntimeSessionConfig &) noexcept;
  [[nodiscard]] RuntimeSessionStatus run_until(std::uint64_t end_ns) noexcept;
  [[nodiscard]] RuntimeSessionStatus request_stop() noexcept;
  [[nodiscard]] RuntimeSessionStats stats() const noexcept;
  /* False means owner_key is not part of this live Session. */
  [[nodiscard]] bool host_status(std::uint64_t owner_key,
                                 RuntimeHostStatus *out) const noexcept;
  /* Retry service on the original Core/Host; never replaces a failed instance. */
  [[nodiscard]] RuntimeSessionStatus retry_host(
      std::uint64_t owner_key) noexcept;
  [[nodiscard]] bool device_metrics(std::size_t device_index,
                                    RuntimeHostMetrics *out) const noexcept;
  [[nodiscard]] bool take_sample(std::size_t device_index,
                                 TemperatureSample *out) noexcept;
  [[nodiscard]] std::uint64_t now_ns() const noexcept;
  /* Drain all samples first; Busy keeps this Session and its Hosts live. */
  [[nodiscard]] RuntimeSessionStatus close() noexcept;
  [[nodiscard]] RuntimeHostStatus last_host_status() const noexcept;

private:
  static uim::sim::DispatchStatus dispatch(std::uint64_t event_key,
                                           void *context) noexcept;
  [[nodiscard]] RuntimeSessionStatus map_host_status(
      RuntimeHostStatus) const noexcept;
  void clear_closed_resources() noexcept;

  RuntimeSessionConfig config_{};
  /* Declaration order makes destruction Hosts -> Providers -> HAL -> DES. */
  std::unique_ptr<uim::sim::DesLoop> des_;
  std::unique_ptr<SimulationClockTimerHal> hal_;
  std::vector<std::unique_ptr<VirtualTemperatureProvider>> providers_;
  std::vector<std::unique_ptr<SimulationRuntimeHost>> hosts_;
  std::vector<unsigned char> pending_service_;
  std::vector<RuntimeHostStatus> host_faults_;
  RuntimeSessionStats counters_{};
  RuntimeHostStatus last_host_status_ = RuntimeHostStatus::Ok;
  std::uint64_t last_time_ns_ = 0;
  bool opened_ = false;
  bool stopping_ = false;
  bool metrics_absorbed_ = false;
};

} // namespace uim::platforms::simulation

#endif // UIM_SIMULATION_RUNTIME_SESSION_HPP
