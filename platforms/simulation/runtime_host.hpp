#ifndef UIM_SIMULATION_RUNTIME_HOST_HPP
#define UIM_SIMULATION_RUNTIME_HOST_HPP

#include "clock_timer_hal.hpp"
#include "provider_endpoint.hpp"
#include "provider_route_table.hpp"
#include "uim/core.h"
#include "uim/core_runtime.h"
#include "uim/core_provider_registry.h"
#include "uim/core_messaging.h"
#include "uim/core_identity.h"
#include "uim/core_routing.h"
#include "uim/core_capability.h"
#include "uim/core_remote_capability.h"
#include "uim/core_resource.h"
#include "uim/core_task.h"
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
  std::uint32_t capability_kind =
      UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
  unsigned char provider_request_code = static_cast<unsigned char>('T');
  bool periodic_sampling_enabled = true;
  /* A Core may participate in networking without exposing the temperature
     Provider used by this virtual Host. */
  bool temperature_provider_enabled = true;
  bool messaging_enabled = false;
  std::uint64_t network_address = 0;
  std::uint64_t network_session_generation = 0;
  std::uint64_t message_outbound_capacity = 4;
  std::uint64_t message_inbound_capacity = 4;
  std::uint64_t message_max_payload_bytes = 256;
  bool identity_enabled = false;
  bool routing_enabled = false;
  std::uint64_t route_capacity = 64;
  std::uint64_t route_discovery_capacity = 128;
  std::uint64_t route_pending_capacity = 32;
  std::uint64_t route_duplicate_capacity = 128;
  std::uint64_t route_max_hops = 16;
  std::uint64_t route_lease_ns = 1000;
  std::uint64_t route_pending_timeout_ns = 1000;
  std::array<std::uint8_t, UIM_CORE_IDENTITY_DEVICE_ID_BYTES> device_id{};
  std::array<std::uint8_t, UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES> private_seed{};
  std::vector<uim_identity_trusted_device_v1_t> trusted_devices;
  std::uint64_t identity_hello_interval_ns = 10;
  std::uint64_t identity_neighbor_lease_ns = 30;
  std::uint64_t identity_max_neighbors = 100;
  bool remote_capability_enabled = false;
  std::vector<uim_core_remote_capability_peer_v1_t>
      remote_capability_allowed_peers;
  std::uint64_t remote_capability_timeout_ns = 1000;
  bool resource_management_enabled = false;
  std::vector<uim_core_resource_peer_v1_t> resource_allowed_peers;
  std::uint64_t resource_max_in_flight = 8;
  std::uint64_t resource_response_capacity = 8;
  std::uint64_t resource_cache_capacity = 16;
  std::uint64_t resource_cache_ttl_ns = 1000;
  std::uint64_t resource_request_timeout_ns = 1000;
  bool task_management_enabled = false;
  std::uint64_t task_capacity = 16;
  std::uint64_t task_max_description_bytes = 1;
};

struct TemperatureSample {
  std::uint64_t operation_sequence;
  std::uint64_t virtual_time_ns;
  std::int32_t milli_celsius;
};

struct RuntimeHostMetrics {
  std::uint64_t provider_requests = 0;
  std::uint64_t provider_responses = 0;
  /* Existing completions_consumed counts Host-consumed sample completions. */
  std::uint64_t completions_consumed = 0;
  std::uint64_t internal_completions_consumed = 0;
  std::uint64_t samples_produced = 0;
  std::uint64_t core_allocator_current_bytes = 0;
  std::uint64_t core_allocator_peak_bytes = 0;
  uim_core_routing_metrics_v1_t routing{};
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
  [[nodiscard]] RuntimeHostStatus stop_periodic_source() noexcept;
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
  /* Object and owned vector capacities; excludes Core allocator and allocator metadata. */
  [[nodiscard]] std::uint64_t owned_storage_bytes() const noexcept;
  [[nodiscard]] bool messaging_enabled() const noexcept;
  [[nodiscard]] uim_status_t send_message(
      std::uint64_t destination, std::uint32_t type, const void *payload,
      std::uint64_t payload_size,
      uim_core_message_id_v1_t *out_id) noexcept;
  [[nodiscard]] uim_status_t send_routed_message(
      const std::uint8_t destination_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
      std::uint32_t type, const void *payload, std::uint64_t payload_size,
      uim_core_message_id_v1_t *out_id) noexcept;
  [[nodiscard]] const std::array<std::uint8_t,
      UIM_CORE_IDENTITY_DEVICE_ID_BYTES> &device_id() const noexcept;
  [[nodiscard]] uim_status_t peek_message(
      uim_core_message_view_v1_t *out_view, void *frame,
      std::uint64_t frame_capacity, std::uint64_t *out_required) const noexcept;
  [[nodiscard]] uim_status_t consume_message(
      const uim_core_message_id_v1_t *id) noexcept;
  [[nodiscard]] uim_status_t deliver_message(
      const void *frame, std::uint64_t frame_size) noexcept;
  [[nodiscard]] uim_status_t deliver_message_at(
      const void *frame, std::uint64_t frame_size,
      const uim_time_point_v1_t *received_at) noexcept;
  [[nodiscard]] bool has_pending_delivery_service() const noexcept;
  [[nodiscard]] RuntimeHostStatus service_pending_delivery() noexcept;
  [[nodiscard]] uim_status_t identity_poll(
      const uim_time_point_v1_t *now) noexcept;
  /* Called when the bounded transport queue releases an outbound slot. */
  [[nodiscard]] uim_status_t transport_ready(std::uint64_t now_ns) noexcept;
  [[nodiscard]] uim_status_t identity_wake(
      const uim_time_point_v1_t *now) noexcept;
  [[nodiscard]] uim_status_t remote_capability_query(
      const std::uint8_t peer_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
      std::uint32_t cursor, const uim_time_point_v1_t *now,
      std::uint64_t *out_request_id) noexcept;
  [[nodiscard]] uim_status_t remote_capability_invoke(
      const uim_remote_capability_reference_v1_t *reference,
      std::uint32_t operation_kind, const uim_time_point_v1_t *now,
      std::uint64_t *out_request_id) noexcept;
  [[nodiscard]] uim_status_t remote_capability_retry(
      std::uint64_t request_id, const uim_time_point_v1_t *now) noexcept;
  [[nodiscard]] uim_status_t remote_capability_response_next(
      uim_core_remote_capability_response_v1_t *out) noexcept;
  [[nodiscard]] uim_status_t capability_count(
      std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t capability_at(
      std::uint64_t index, uim_capability_id_v1_t *out_id,
      uim_capability_view_v1_t *out_view) const noexcept;
  [[nodiscard]] uim_status_t remote_capability_cache_count(
      const uim_time_point_v1_t *now, std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t remote_capability_cache_at(
      const uim_time_point_v1_t *now, std::uint64_t index,
      uim_core_remote_capability_cache_entry_v1_t *out_entry) const noexcept;
  [[nodiscard]] uim_status_t resource_snapshot(
      uim_core_resource_snapshot_v1_t *out) const noexcept;
  [[nodiscard]] uim_status_t resource_query(
      const std::uint8_t peer_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
      std::uint64_t *out_request_id) noexcept;
  [[nodiscard]] uim_status_t resource_response_next(
      uim_core_resource_response_v1_t *out) noexcept;
  [[nodiscard]] uim_status_t resource_cache_count(
      std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t resource_cache_at(
      std::uint64_t index, uim_core_resource_cache_entry_v1_t *out_entry) const noexcept;
  [[nodiscard]] uim_status_t task_submit(
      const uim_task_descriptor_v1_t *, uim_task_id_v1_t *) noexcept;
  [[nodiscard]] uim_status_t task_query(
      const uim_task_id_v1_t *, uim_task_view_v1_t *) const noexcept;
  [[nodiscard]] uim_status_t task_assign_remote(
      const uim_task_id_v1_t *, uim_task_assignment_v1_t *) noexcept;
  [[nodiscard]] uim_status_t task_assignment_query(
      const uim_task_id_v1_t *, uim_task_assignment_v1_t *) const noexcept;
  [[nodiscard]] uim_status_t task_cancel(const uim_task_id_v1_t *) noexcept;
  [[nodiscard]] uim_status_t task_result_consume(
      const uim_task_id_v1_t *, void *, std::uint64_t,
      std::uint64_t *) noexcept;
  [[nodiscard]] uim_status_t task_release(const uim_task_id_v1_t *) noexcept;
  [[nodiscard]] uim_status_t identity_neighbor_count(
      const uim_time_point_v1_t *now, std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t identity_neighbor_at(
      const uim_time_point_v1_t *now, std::uint64_t index,
      uim_core_identity_neighbor_v1_t *out_neighbor) const noexcept;
  [[nodiscard]] uim_status_t receive_authenticated_message(
      uim_core_authenticated_message_view_v1_t *out_view, void *payload,
      std::uint64_t payload_capacity, std::uint64_t *out_required) noexcept;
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
  bool pending_delivery_service_ = false;
  bool source_active_ = false;
  bool opened_ = false;
  bool started_ = false;
  bool quiescing_ = false;
  bool provider_registered_ = false;
  uim_capability_id_v1_t temperature_capability_id_{};
  bool capability_registered_ = false;
  std::int32_t last_core_status_ = UIM_OK;
  std::int32_t last_duplicate_response_status_ = UIM_OK;
  RuntimeHostMetrics metrics_{};
};

} // namespace uim::platforms::simulation

#endif // UIM_SIMULATION_RUNTIME_HOST_HPP
