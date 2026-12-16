#ifndef UIM_SIMULATION_RUNTIME_HOST_HPP
#define UIM_SIMULATION_RUNTIME_HOST_HPP

#include "clock_timer_hal.hpp"
#include "provider_endpoint.hpp"
#include "provider_route_table.hpp"
#include "uim/core.h"
#include "uim/core_runtime.h"
#include "uim/core_provider_registry.h"
#include "uim/core_messaging.h"
#include "virtual_temperature_provider.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace uim::platforms::simulation {

enum class RuntimeHostStatus {
  Ok,
  Busy,
  InvalidArgument,
  InvalidState,
  Capacity,
  TimeOverflow,
  CoreError,
  HalError,
  ProviderError,
};

struct RuntimeHostConfig {
  std::uint64_t owner_key = 1;
  std::uint64_t time_domain_id = 1;
  std::uint64_t epoch_id = 1;
  std::uint64_t allocator_budget_bytes = UINT64_C(1) << 20;
  std::uint64_t first_deadline_ns = 10;
  std::uint64_t period_ns = 10;
  std::uint64_t event_capacity = 4;
  std::uint64_t max_event_payload_bytes = 64;
  std::uint64_t timer_capacity = 1;
  std::uint64_t operation_capacity = 1;
  std::uint64_t completion_capacity = 1;
  std::uint64_t max_request_bytes = 1;
  std::uint64_t max_result_bytes = 4;
  std::uint64_t max_timer_events_per_poll = 8;
  std::size_t sample_capacity = 16;
  std::size_t service_iteration_limit = 8;
  std::uint32_t operation_kind = 1;
  bool messaging_enabled = false;
  std::uint64_t network_address = 0;
  std::uint64_t network_session_generation = 0;
  std::uint64_t message_outbound_capacity = 4;
  std::uint64_t message_inbound_capacity = 4;
  std::uint64_t message_max_payload_bytes = 256;
};

struct TemperatureSample {
  std::uint64_t operation_sequence;
  std::uint64_t virtual_time_ns;
  std::int32_t milli_celsius;
};

struct RuntimeHostMetrics {
  std::uint64_t provider_requests = 0;
  std::uint64_t provider_responses = 0;
  std::uint64_t completions_consumed = 0;
  std::uint64_t samples_produced = 0;
  std::uint64_t core_allocator_current_bytes = 0;
  std::uint64_t core_allocator_peak_bytes = 0;
};

class SimulationRuntimeHost final {
public:
  /*
   * The HAL is shared infrastructure: every host using the same DES clock
   * must be configured with the same time_domain_id and epoch_id. Call close()
   * and obtain Ok before destroying a host; Busy means its Core remains live
   * and the host must stay available for further servicing. The destructor
   * attempts graceful close and terminates if a live Core remains.
   */
  SimulationRuntimeHost(SimulationClockTimerHal &hal,
                        VirtualTemperatureProvider &provider,
                        RuntimeHostConfig config) noexcept;
  SimulationRuntimeHost(const SimulationRuntimeHost &) = delete;
  SimulationRuntimeHost &operator=(const SimulationRuntimeHost &) = delete;
  SimulationRuntimeHost(SimulationRuntimeHost &&) = delete;
  SimulationRuntimeHost &operator=(SimulationRuntimeHost &&) = delete;
  ~SimulationRuntimeHost() noexcept;

  [[nodiscard]] RuntimeHostStatus open() noexcept;
  [[nodiscard]] RuntimeHostStatus start() noexcept;
  [[nodiscard]] RuntimeHostStatus service() noexcept;
  /* Called by the DES dispatcher after HAL consumed this host's wake token. */
  [[nodiscard]] RuntimeHostStatus on_wake() noexcept;
  [[nodiscard]] RuntimeHostStatus stop() noexcept;
  [[nodiscard]] RuntimeHostStatus close() noexcept;
  /* Serial, quiescent route replacement: Core commits first; the prevalidated
     fixed route slot then commits without allocation or failure. */
  [[nodiscard]] RuntimeHostStatus replace_provider_endpoint(
      std::uint32_t operation_kind, ProviderEndpoint *endpoint) noexcept;
  [[nodiscard]] bool take_sample(TemperatureSample *out) noexcept;
  [[nodiscard]] std::size_t pending_samples() const noexcept;
  [[nodiscard]] std::uint64_t owner_key() const noexcept;
  [[nodiscard]] bool is_open() const noexcept;
  [[nodiscard]] std::int32_t last_core_status() const noexcept;
  [[nodiscard]] std::int32_t last_duplicate_response_status() const noexcept;
  [[nodiscard]] RuntimeHostMetrics metrics() const noexcept;
  [[nodiscard]] bool messaging_enabled() const noexcept;
  [[nodiscard]] uim_status_t send_message(
      std::uint64_t destination, std::uint32_t type, const void *payload,
      std::uint64_t payload_size,
      uim_core_message_id_v1_t *out_id) noexcept;
  [[nodiscard]] uim_status_t peek_message(
      uim_core_message_view_v1_t *out_view, void *frame,
      std::uint64_t frame_capacity, std::uint64_t *out_required) const noexcept;
  [[nodiscard]] uim_status_t consume_message(
      const uim_core_message_id_v1_t *id) noexcept;
  [[nodiscard]] uim_status_t deliver_message(
      const void *frame, std::uint64_t frame_size) noexcept;
  [[nodiscard]] uim_status_t receive_message(
      uim_core_message_view_v1_t *out_view, void *payload,
      std::uint64_t payload_capacity,
      std::uint64_t *out_required) noexcept;

private:
  struct AllocatorContext;
  struct PendingResponse {
    uim_operation_id_v1_t operation_id{};
    std::uint64_t operation_sequence = 0;
    std::uint64_t deadline_ns = 0;
    ProviderResponsePlan plan{};
    bool active = false;
  };

  static void *allocate_core(void *, std::size_t, std::size_t);
  static void deallocate_core(void *, void *, std::size_t, std::size_t);
  [[nodiscard]] RuntimeHostStatus service_at(std::uint64_t now_ns) noexcept;
  [[nodiscard]] RuntimeHostStatus
  poll_core(std::uint64_t now_ns, uim_core_poll_result_v1_t *) noexcept;
  [[nodiscard]] RuntimeHostStatus drain_requests(std::uint64_t now_ns,
                                                 bool *out_progress) noexcept;
  [[nodiscard]] RuntimeHostStatus
  drain_cancellations(std::uint64_t now_ns, bool *out_progress) noexcept;
  [[nodiscard]] RuntimeHostStatus drain_completions(
      std::uint64_t now_ns, bool *out_progress) noexcept;
  [[nodiscard]] RuntimeHostStatus
  deliver_pending_response(std::uint64_t now_ns, bool *out_progress) noexcept;
  [[nodiscard]] RuntimeHostStatus
  schedule_response(const uim_operation_id_v1_t &, std::uint64_t,
                    const ProviderResponsePlan &,
                    std::uint64_t now_ns) noexcept;
  [[nodiscard]] RuntimeHostStatus arm_next_wake() noexcept;
  [[nodiscard]] RuntimeHostStatus release_terminal_source() noexcept;
  [[nodiscard]] bool source_is_terminal(std::uint32_t state) const noexcept;
  [[nodiscard]] static RuntimeHostStatus map_core_status(uim_status_t) noexcept;
  [[nodiscard]] static uim_time_point_v1_t
  time_point(std::uint64_t, std::uint64_t, std::uint64_t) noexcept;

  SimulationClockTimerHal &hal_;
  VirtualTemperatureProvider &provider_;
  VirtualTemperatureEndpoint endpoint_;
  ProviderRouteTable routes_;
  RuntimeHostConfig config_;
  std::unique_ptr<AllocatorContext> allocator_context_;
  uim_core_t *core_ = nullptr;
  uim_core_runtime_t *runtime_ = nullptr;
  uim_periodic_source_id_v1_t source_id_{};
  std::vector<unsigned char> request_buffer_;
  std::vector<unsigned char> result_buffer_;
  std::vector<TemperatureSample> samples_;
  std::size_t sample_head_ = 0;
  std::size_t sample_tail_ = 0;
  std::size_t sample_count_ = 0;
  PendingResponse pending_response_{};
  std::uint64_t core_wake_ns_ = 0;
  bool core_wake_valid_ = false;
  bool source_active_ = false;
  bool opened_ = false;
  bool started_ = false;
  bool quiescing_ = false;
  bool provider_registered_ = false;
  std::int32_t last_core_status_ = UIM_OK;
  std::int32_t last_duplicate_response_status_ = UIM_OK;
  RuntimeHostMetrics metrics_{};
};

} // namespace uim::platforms::simulation

#endif // UIM_SIMULATION_RUNTIME_HOST_HPP
