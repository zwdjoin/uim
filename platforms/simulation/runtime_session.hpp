#ifndef UIM_SIMULATION_RUNTIME_SESSION_HPP
#define UIM_SIMULATION_RUNTIME_SESSION_HPP

#include "runtime_host.hpp"
#include "virtual_network.hpp"
#include "des_loop.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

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
  NotNeighbor,
  HostError,
};

enum class RuntimeTopologyKind {
  FullMesh,
  Chain,
  Ring,
  Grid,
  Star,
  Explicit,
};

/* These rates form a deterministic virtual accounting model. Frame charges
   count Core frames accepted by the medium and frames actually delivered;
   compute charges count Host identity/service/wake calls. Power is integrated
   as uW * virtual ns / 1e9 into integer uJ with a retained fractional
   remainder. Activity charges add to awake/sleep baseline power. These values
   are not calibrated predictions of physical device power. */
struct RuntimeVirtualEnergyConfig {
  std::uint64_t tx_uj_per_frame = 0U;
  std::uint64_t rx_uj_per_delivered_frame = 0U;
  std::uint64_t compute_uj_per_host_service = 0U;
  std::uint64_t idle_power_uw = 0U;
  std::uint64_t sleep_power_uw = 0U;
};

struct RuntimeVirtualEnergyMetrics {
  std::uint64_t tx_uj = 0U;
  std::uint64_t rx_uj = 0U;
  std::uint64_t compute_uj = 0U;
  std::uint64_t idle_uj = 0U;
  std::uint64_t sleep_uj = 0U;
};

/* Optional per-Core overrides used by configured simulation scenarios. An
   empty override list preserves the historical homogeneous Session config. */
struct RuntimeDeviceConfig {
  bool temperature_provider_enabled = true;
  /* Legacy field names are retained; these int32 values also carry the
     configured reading and step for the selected environmental capability. */
  std::int32_t initial_milli_celsius = 20000;
  std::int32_t step_milli_celsius = 250;
  std::uint64_t allocator_budget_bytes = UINT64_C(1) << 20;
  std::uint64_t task_capacity = 16;
  std::uint32_t environment_capability_kind =
      UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
};

struct RuntimeSleepMetrics {
  std::uint64_t requests = 0U;
  std::uint64_t approvals = 0U;
  std::uint64_t vetoes = 0U;
  std::uint64_t commits = 0U;
  std::uint64_t wakeups = 0U;
  std::uint64_t devices_sleeping = 0U;
};

struct RuntimeSessionConfig {
  std::size_t device_count = 1;
  /* FullMesh preserves the historical default. Grid is row-major and uses
     grid_columns, or ceil(sqrt(device_count)) when it is zero. */
  RuntimeTopologyKind topology = RuntimeTopologyKind::FullMesh;
  /* If present, contains exactly one bounded override per Core. */
  std::vector<RuntimeDeviceConfig> device_configs;
  std::size_t grid_columns = 0;
  /* Explicit edges are undirected pairs; runtime set_link remains directional. */
  std::vector<std::pair<std::size_t, std::size_t>> topology_links;
  std::uint64_t initial_time_ns = 0;
  std::uint64_t time_domain_id = 1;
  std::uint64_t epoch_id = 1;
  std::uint64_t period_ns = 10;
  std::int32_t initial_milli_celsius = 20000;
  std::int32_t step_milli_celsius = 250;
  std::size_t sample_capacity_per_device = 1024;
  std::size_t max_events_per_run = 1000000;
  std::uint64_t allocator_budget_bytes = UINT64_C(1) << 20;
  bool network_enabled = false;
  bool identity_enabled = false;
  bool routing_enabled = false;
  bool remote_capability_enabled = false;
  std::uint64_t identity_hello_interval_ns = 10;
  std::uint64_t identity_neighbor_lease_ns = 30;
  std::uint64_t network_latency_ns = 1;
  /* Caller-chosen nonzero generation for this Core messaging session; it is
     separate from the DES time epoch and is carried in each message ID. */
  std::uint64_t network_session_generation = 1;
  std::size_t network_packet_capacity = 256;
  std::uint64_t message_queue_capacity_per_core = 8;
  std::uint64_t message_max_payload_bytes = 256;
  std::uint64_t route_capacity_per_core = 64;
  std::uint64_t route_discovery_capacity_per_core = 128;
  std::uint64_t route_pending_capacity_per_core = 32;
  std::uint64_t route_duplicate_capacity_per_core = 128;
  std::uint64_t route_max_hops = 16;
  std::uint64_t route_lease_ns = 1000;
  std::uint64_t route_pending_timeout_ns = 1000;
  std::uint64_t remote_capability_timeout_ns = 1000;
  std::uint64_t network_drop_every_n = 0;
  std::uint64_t network_duplicate_every_n = 0;
  std::uint64_t network_reorder_delay_ns = 0;
  RuntimeVirtualEnergyConfig virtual_energy{};
  /* (caller device index, provider device index). No grants means default deny. */
  std::vector<std::pair<std::size_t, std::size_t>>
      remote_capability_grants;
  /* Resource query grants are mutual and explicit: either endpoint may query
     the other. This does not expose Simulator energy/reachability to Core. */
  bool resource_management_enabled = false;
  std::vector<std::pair<std::size_t, std::size_t>> resource_query_grants;
  std::uint64_t resource_max_in_flight_per_device = 8;
  std::uint64_t resource_response_capacity_per_device = 8;
  std::uint64_t resource_cache_capacity_per_device = 16;
  std::uint64_t resource_cache_ttl_ns = 1000;
  std::uint64_t resource_request_timeout_ns = 1000;
  bool task_management_enabled = false;
  std::uint64_t task_capacity_per_device = 16;
  std::uint64_t task_max_description_bytes = 1;
};

struct RuntimeSessionStats {
  std::size_t configured_devices = 0;
  std::size_t cores_created = 0;
  std::size_t cores_started = 0;
  std::size_t cores_stopped = 0;
  std::size_t cores_closed = 0;
  std::uint64_t events_dispatched = 0;
  std::uint64_t provider_requests = 0;
  std::uint64_t provider_responses = 0;
  /* Backward-compatible alias for external Host-consumed completions. */
  std::uint64_t completions_consumed = 0;
  std::uint64_t external_completions_consumed = 0;
  std::uint64_t internal_completions_consumed = 0;
  std::uint64_t samples_produced = 0;
  std::uint64_t core_allocator_current_bytes = 0;
  std::uint64_t sum_core_allocator_peak_bytes = 0;
  VirtualNetworkMetrics network{};
  std::size_t des_events_remaining = 0;
  std::uint64_t des_current_time_ns = 0;
  std::uint64_t des_next_event_time_ns = 0;
  bool des_next_event_available = false;
  RuntimeHostStatus last_host_status = RuntimeHostStatus::Ok;
  RuntimeSleepMetrics sleep{};
  RuntimeVirtualEnergyMetrics virtual_energy{};
};

struct RuntimeSessionResourceMetrics {
  std::uint64_t core_allocator_current_bytes = 0;
  std::uint64_t core_allocator_peak_sum_bytes = 0;
  std::uint64_t host_owned_storage_bytes = 0;
  std::uint64_t des_owned_storage_bytes = 0;
  std::uint64_t hal_owned_storage_bytes = 0;
  std::uint64_t virtual_network_owned_storage_bytes = 0;
  std::uint64_t other_owned_storage_bytes = 0;
  std::uint64_t accounted_owned_storage_bytes = 0;
  /* Excludes allocator bookkeeping and process/library internals. */
  bool storage_is_capacity_based = true;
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
  [[nodiscard]] RuntimeSessionStatus run_until(
      std::uint64_t end_ns, uim::sim::RunBoundary boundary = nullptr,
      void* boundary_context = nullptr,
      std::uint64_t safe_end_ns = 0,
      bool safe_end_is_scenario_event = false) noexcept;
  [[nodiscard]] std::uint64_t stop_drain_window_ns() const noexcept;
  [[nodiscard]] RuntimeSessionStatus request_stop() noexcept;
  [[nodiscard]] RuntimeSessionStats stats() const noexcept;
  [[nodiscard]] RuntimeSessionResourceMetrics resource_metrics() const noexcept;
  /* False means owner_key is not part of this live Session. */
  [[nodiscard]] bool host_status(std::uint64_t owner_key,
                                 RuntimeHostStatus *out) const noexcept;
  /* Retry service on the original Core/Host; never replaces a failed instance. */
  [[nodiscard]] RuntimeSessionStatus retry_host(
      std::uint64_t owner_key) noexcept;
  /* Ok means Core copied the payload into its bounded outbox. Transport
     acceptance and destination-Core inbox acceptance are separate metrics. */
  [[nodiscard]] RuntimeSessionStatus send_message(
      std::size_t source_device, std::size_t destination_device,
      std::uint32_t message_type, const void *payload,
      std::uint64_t payload_size) noexcept;
  [[nodiscard]] uim_status_t receive_message(
      std::size_t device_index, uim_core_message_view_v1_t *out_view,
      void *payload, std::uint64_t payload_capacity,
      std::uint64_t *out_required) noexcept;
  [[nodiscard]] uim_status_t identity_neighbor_count(
      std::size_t device_index, std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t identity_neighbor_at(
      std::size_t device_index, std::uint64_t index,
      uim_core_identity_neighbor_v1_t *out_neighbor) const noexcept;
  [[nodiscard]] uim_status_t capability_count(
      std::size_t device_index, std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t capability_at(
      std::size_t device_index, std::uint64_t index,
      uim_capability_id_v1_t *out_id,
      uim_capability_view_v1_t *out_view) const noexcept;
  [[nodiscard]] uim_status_t remote_capability_query(
      std::size_t caller_device, std::size_t provider_device,
      std::uint32_t cursor, std::uint64_t *out_request_id) noexcept;
  [[nodiscard]] uim_status_t remote_capability_invoke(
      std::size_t caller_device,
      const uim_remote_capability_reference_v1_t *reference,
      std::uint32_t operation_kind, std::uint64_t *out_request_id) noexcept;
  [[nodiscard]] uim_status_t remote_capability_retry(
      std::size_t caller_device, std::uint64_t request_id) noexcept;
  [[nodiscard]] uim_status_t remote_capability_response_next(
      std::size_t device_index,
      uim_core_remote_capability_response_v1_t *out) noexcept;
  [[nodiscard]] uim_status_t remote_capability_cache_count(
      std::size_t device_index, std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t remote_capability_cache_at(
      std::size_t device_index, std::uint64_t index,
      uim_core_remote_capability_cache_entry_v1_t *out_entry) const noexcept;
  [[nodiscard]] uim_status_t resource_snapshot(
      std::size_t device_index,
      uim_core_resource_snapshot_v1_t *out_snapshot) const noexcept;
  [[nodiscard]] uim_status_t resource_query(
      std::size_t caller_device, std::size_t peer_device,
      std::uint64_t *out_request_id) noexcept;
  [[nodiscard]] uim_status_t resource_response_next(
      std::size_t device_index, uim_core_resource_response_v1_t *out) noexcept;
  [[nodiscard]] uim_status_t resource_cache_count(
      std::size_t device_index, std::uint64_t *out_count) const noexcept;
  [[nodiscard]] uim_status_t resource_cache_at(
      std::size_t device_index, std::uint64_t index,
      uim_core_resource_cache_entry_v1_t *out_entry) const noexcept;
  [[nodiscard]] uim_status_t task_submit(
      std::size_t device_index, const uim_task_descriptor_v1_t *,
      uim_task_id_v1_t *) noexcept;
  [[nodiscard]] uim_status_t task_query(
      std::size_t device_index, const uim_task_id_v1_t *,
      uim_task_view_v1_t *) const noexcept;
  [[nodiscard]] uim_status_t task_assign_remote(
      std::size_t device_index, const uim_task_id_v1_t *,
      uim_task_assignment_v1_t *) noexcept;
  [[nodiscard]] uim_status_t task_assignment_query(
      std::size_t device_index, const uim_task_id_v1_t *,
      uim_task_assignment_v1_t *) const noexcept;
  [[nodiscard]] uim_status_t task_cancel(
      std::size_t device_index, const uim_task_id_v1_t *) noexcept;
  [[nodiscard]] uim_status_t task_result_consume(
      std::size_t device_index, const uim_task_id_v1_t *, void *,
      std::uint64_t, std::uint64_t *) noexcept;
  [[nodiscard]] uim_status_t task_release(
      std::size_t device_index, const uim_task_id_v1_t *) noexcept;
  [[nodiscard]] uim_status_t receive_authenticated_message(
      std::size_t device_index,
      uim_core_authenticated_message_view_v1_t *out_view, void *payload,
      std::uint64_t payload_capacity, std::uint64_t *out_required) noexcept;
  [[nodiscard]] bool set_link(std::size_t source_device,
                              std::size_t destination_device,
                              bool connected) noexcept;
  /* Simulates network membership; it does not stop or destroy the Core. */
  [[nodiscard]] bool set_device_network_online(std::size_t device_index,
                                               bool online) noexcept;
  [[nodiscard]] bool device_network_online(std::size_t device_index,
                                           bool *out_online) const noexcept;
  [[nodiscard]] bool network_direct_peer_at(
      std::size_t device_index, std::size_t index,
      std::size_t *out_peer_device) const noexcept;
  [[nodiscard]] bool network_direct_peer_count(
      std::size_t device_index, std::size_t *out_count) const noexcept;
  /* Sleeps the virtual network interface while the Core and its local timers
     continue. A neighbor vetoes sleep when it would lose its last other
     authenticated live neighbor. duration_ns must be nonzero. */
  [[nodiscard]] RuntimeSessionStatus request_device_sleep(
      std::size_t device_index, std::uint64_t duration_ns) noexcept;
  [[nodiscard]] bool device_sleeping(std::size_t device_index,
                                     bool *out_sleeping) const noexcept;
  [[nodiscard]] bool device_virtual_energy(
      std::size_t device_index,
      RuntimeVirtualEnergyMetrics *out_metrics) const noexcept;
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
  [[nodiscard]] uim::sim::DispatchStatus dispatch_identity_tick() noexcept;
  [[nodiscard]] uim::sim::DispatchStatus dispatch_sleep_wake(
      std::uint64_t event_key) noexcept;
  [[nodiscard]] VirtualNetworkStatus pump_network() noexcept;
  void account_energy_until(std::uint64_t now_ns) noexcept;
  void sync_network_energy() noexcept;
  void charge_compute(std::size_t device_index) noexcept;
  [[nodiscard]] bool sleep_is_safe(std::size_t device_index,
                                   std::uint64_t now_ns) const noexcept;
  [[nodiscard]] bool configure_network_topology() noexcept;
  [[nodiscard]] RuntimeSessionStatus map_host_status(
      RuntimeHostStatus) const noexcept;
  void clear_closed_resources() noexcept;

  RuntimeSessionConfig config_{};
  /* Declaration order makes destruction Hosts -> Providers -> HAL -> DES. */
  std::unique_ptr<uim::sim::DesLoop> des_;
  std::unique_ptr<SimulationClockTimerHal> hal_;
  std::unique_ptr<VirtualNetwork> network_;
  std::vector<std::unique_ptr<VirtualTemperatureProvider>> providers_;
  std::vector<std::unique_ptr<SimulationRuntimeHost>> hosts_;
  std::vector<SimulationRuntimeHost *> network_hosts_;
  std::vector<unsigned char> pending_service_;
  std::vector<RuntimeHostStatus> host_faults_;
  std::vector<unsigned char> hosts_stopped_;
  struct DeviceSleepState {
    bool sleeping = false;
    bool wake_scheduled = false;
    std::uint32_t generation = 0U;
    uim::sim::EventToken wake_token{};
  };
  struct DeviceEnergyState {
    RuntimeVirtualEnergyMetrics metrics{};
    std::uint64_t idle_fraction_numerator = 0U;
    std::uint64_t sleep_fraction_numerator = 0U;
  };
  std::vector<DeviceSleepState> sleep_states_;
  std::vector<DeviceEnergyState> energy_states_;
  std::vector<std::uint64_t> network_tx_seen_;
  std::vector<std::uint64_t> network_rx_seen_;
  RuntimeSleepMetrics sleep_metrics_{};
  std::uint64_t energy_last_accounted_ns_ = 0U;
  RuntimeSessionStats counters_{};
  uim::sim::EventToken identity_tick_token_{};
  bool identity_tick_scheduled_ = false;
  RuntimeHostStatus last_host_status_ = RuntimeHostStatus::Ok;
  std::uint64_t last_time_ns_ = 0;
  bool opened_ = false;
  bool stopping_ = false;
  bool draining_ = false;
  bool metrics_absorbed_ = false;
};

} // namespace uim::platforms::simulation

#endif // UIM_SIMULATION_RUNTIME_SESSION_HPP
