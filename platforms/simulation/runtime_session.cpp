#include "runtime_session.hpp"

#include "des_loop.hpp"

#include <openssl/crypto.h>
#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <new>
#include <exception>

namespace uim::platforms::simulation {
namespace {
constexpr std::size_t kMaximumDevices = 100U;
static_assert(kMaximumDevices < (std::size_t{1U} << 31U),
              "Session HAL event keys must not use the network event tag bit");
constexpr std::uint64_t kNetworkAddressBase = UINT64_C(0x100000000);
constexpr std::size_t kMaximumBufferedSamples = 1000000U;
constexpr std::size_t kMaximumEventsPerRun = 1000100U;
constexpr std::uint64_t kHostEventCapacity = 8U;
constexpr std::uint64_t kIdentityTickEvent = UINT64_C(1) << 62U;
constexpr std::uint64_t kSleepEvent = UINT64_C(1) << 61U;
constexpr std::uint64_t kSleepGenerationMask = UINT64_C(0x1fffffff);
constexpr std::uint64_t kSleepDeviceMask = UINT64_C(0xffffffff);
constexpr std::uint64_t kNanosecondsPerSecond = UINT64_C(1000000000);
constexpr std::uint64_t kMaximumEventPayload = 64U;
constexpr std::uint64_t kSingleTimerAndOperation = 1U;
constexpr std::uint64_t kRequestBytes = 1U;
constexpr std::uint64_t kResultBytes = 4U;
constexpr std::uint64_t kTimerEventsPerPoll = 8U;
constexpr std::size_t kServiceIterations = 8U;
std::uint32_t operation_for_capability(std::uint32_t capability) noexcept {
  if (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1)
    return UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_PERCENT_V1;
  if (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1)
    return UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_PASCAL_V1;
  return UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1;
}

unsigned char request_code_for_capability(std::uint32_t capability) noexcept {
  if (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1)
    return static_cast<unsigned char>('H');
  if (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1)
    return static_cast<unsigned char>('P');
  return static_cast<unsigned char>('T');
}

struct SimulationIdentityCredential {
  std::array<std::uint8_t, UIM_CORE_IDENTITY_DEVICE_ID_BYTES> id{};
  std::array<std::uint8_t, UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES> seed{};
  std::array<std::uint8_t, UIM_CORE_IDENTITY_PUBLIC_KEY_BYTES> public_key{};
};

struct SimulationIdentityCredentials {
  std::array<SimulationIdentityCredential, kMaximumDevices> devices{};
  ~SimulationIdentityCredentials() {
    OPENSSL_cleanse(devices.data(), sizeof(devices));
  }
};

bool make_simulation_credentials(SimulationIdentityCredentials *out,
                                std::size_t count) noexcept {
  if (out == nullptr || count > out->devices.size()) return false;
  for (std::size_t i = 0U; i < count; ++i) {
    auto &credential = out->devices[i];
    static constexpr unsigned char label[] = "UIM simulation test identity v1";
    EVP_MD_CTX *digest = EVP_MD_CTX_new();
    unsigned int digest_size = 0U;
    const std::uint64_t ordinal = static_cast<std::uint64_t>(i + 1U);
    unsigned char ordinal_bytes[8]{};
    for (std::size_t b = 0U; b < 8U; ++b)
      ordinal_bytes[b] = static_cast<unsigned char>(ordinal >> (56U - b * 8U));
    const bool hashed = digest != nullptr &&
        EVP_DigestInit_ex(digest, EVP_sha256(), nullptr) == 1 &&
        EVP_DigestUpdate(digest, label, sizeof(label)) == 1 &&
        EVP_DigestUpdate(digest, ordinal_bytes, sizeof(ordinal_bytes)) == 1 &&
        EVP_DigestFinal_ex(digest, credential.seed.data(), &digest_size) == 1 &&
        digest_size == UIM_CORE_IDENTITY_PRIVATE_SEED_BYTES;
    EVP_MD_CTX_free(digest);
    OPENSSL_cleanse(ordinal_bytes, sizeof(ordinal_bytes));
    if (!hashed) return false;
    static constexpr std::uint8_t id_prefix[8] =
        {'U', 'I', 'M', 'S', 'I', 'M', 1U, 0U};
    std::copy(std::begin(id_prefix), std::end(id_prefix), credential.id.begin());
    for (std::size_t b = 0U; b < 8U; ++b)
      credential.id[8U + b] = static_cast<std::uint8_t>(ordinal >> (56U - b * 8U));
    EVP_PKEY *key = EVP_PKEY_new_raw_private_key(
        EVP_PKEY_ED25519, nullptr, credential.seed.data(),
        credential.seed.size());
    std::size_t public_size = credential.public_key.size();
    const bool derived = key != nullptr &&
        EVP_PKEY_get_raw_public_key(key, credential.public_key.data(),
                                    &public_size) == 1 &&
        public_size == credential.public_key.size();
    EVP_PKEY_free(key);
    if (!derived) return false;
  }
  return true;
}

void add_saturating(std::uint64_t *value, std::uint64_t amount) noexcept {
  if (amount > std::numeric_limits<std::uint64_t>::max() - *value)
    *value = std::numeric_limits<std::uint64_t>::max();
  else
    *value += amount;
}

std::uint64_t multiply_saturating(std::uint64_t left,
                                  std::uint64_t right) noexcept {
  return left != 0U && right > std::numeric_limits<std::uint64_t>::max() / left
      ? std::numeric_limits<std::uint64_t>::max() : left * right;
}

void integrate_power_uw(std::uint64_t power_uw, std::uint64_t elapsed_ns,
                        std::uint64_t *fraction_numerator,
                        std::uint64_t *out_energy_uj) noexcept {
  const std::uint64_t rate_whole = power_uw / kNanosecondsPerSecond;
  const std::uint64_t rate_fraction = power_uw % kNanosecondsPerSecond;
  const std::uint64_t elapsed_whole = elapsed_ns / kNanosecondsPerSecond;
  const std::uint64_t elapsed_fraction = elapsed_ns % kNanosecondsPerSecond;
  const std::uint64_t integer_part = multiply_saturating(rate_whole,
                                                         elapsed_ns);
  const std::uint64_t fractional_whole = multiply_saturating(rate_fraction,
                                                              elapsed_whole);
  const std::uint64_t numerator = rate_fraction * elapsed_fraction +
                                  *fraction_numerator;
  add_saturating(out_energy_uj, integer_part);
  add_saturating(out_energy_uj, fractional_whole);
  add_saturating(out_energy_uj, numerator / kNanosecondsPerSecond);
  *fraction_numerator = numerator % kNanosecondsPerSecond;
}
} // namespace

SimulationRuntimeSession::SimulationRuntimeSession() noexcept = default;

SimulationRuntimeSession::~SimulationRuntimeSession() noexcept {
  if (opened_ && close() != RuntimeSessionStatus::Ok)
    std::terminate();
}

RuntimeSessionStatus SimulationRuntimeSession::open(
    const RuntimeSessionConfig &config) noexcept {
  bool invalid_device_configs = !config.device_configs.empty() &&
      config.device_configs.size() != config.device_count;
  for (const RuntimeDeviceConfig &device : config.device_configs) {
    if (device.allocator_budget_bytes == 0U || device.task_capacity == 0U ||
        device.task_capacity > UINT64_MAX - kSingleTimerAndOperation ||
        device.initial_milli_celsius < -100000 ||
        device.initial_milli_celsius > 200000 ||
        device.step_milli_celsius < -100000 ||
        device.step_milli_celsius > 100000)
      invalid_device_configs = true;
  }
  const bool invalid_identity_config = config.identity_enabled &&
      (!config.network_enabled || config.identity_hello_interval_ns == 0U ||
       config.identity_neighbor_lease_ns < config.identity_hello_interval_ns ||
       config.message_max_payload_bytes <
           UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1 ||
       (config.device_count > 1U &&
        config.network_packet_capacity < config.device_count - 1U) ||
       (config.network_duplicate_every_n != 0U &&
        config.device_count > 1U &&
        config.network_packet_capacity < 2U * (config.device_count - 1U)));
  bool invalid_topology_config = false;
  switch (config.topology) {
  case RuntimeTopologyKind::FullMesh:
  case RuntimeTopologyKind::Chain:
  case RuntimeTopologyKind::Ring:
  case RuntimeTopologyKind::Star:
    invalid_topology_config = config.grid_columns != 0U ||
                              !config.topology_links.empty();
    break;
  case RuntimeTopologyKind::Grid:
    invalid_topology_config = !config.topology_links.empty() ||
        (config.grid_columns != 0U &&
         config.grid_columns > config.device_count);
    break;
  case RuntimeTopologyKind::Explicit: {
    const std::size_t max_edges = config.device_count > 1U &&
            config.device_count <= kMaximumDevices
        ? config.device_count * (config.device_count - 1U) / 2U : 0U;
    invalid_topology_config = config.device_count > kMaximumDevices ||
                              config.grid_columns != 0U ||
                              config.topology_links.size() > max_edges;
    for (std::size_t i = 0U;
         !invalid_topology_config && i < config.topology_links.size(); ++i) {
      const auto [source, destination] = config.topology_links[i];
      if (source >= config.device_count || destination >= config.device_count ||
          source == destination) {
        invalid_topology_config = true;
        break;
      }
      for (std::size_t j = 0U; j < i; ++j) {
        const auto [prior_source, prior_destination] = config.topology_links[j];
        if ((source == prior_source && destination == prior_destination) ||
            (source == prior_destination && destination == prior_source)) {
          invalid_topology_config = true;
          break;
        }
      }
    }
    break;
  }
  default:
    invalid_topology_config = true;
    break;
  }
  if (opened_ || des_ || hal_ || !hosts_.empty() || !providers_.empty())
    return RuntimeSessionStatus::InvalidState;
  if (config.device_count == 0U || config.device_count > kMaximumDevices ||
      invalid_device_configs ||
      config.time_domain_id == 0U || config.epoch_id == 0U ||
      config.period_ns == 0U || config.sample_capacity_per_device == 0U ||
      config.sample_capacity_per_device >
          kMaximumBufferedSamples / config.device_count ||
      config.max_events_per_run == 0U ||
      config.max_events_per_run > kMaximumEventsPerRun ||
      config.allocator_budget_bytes == 0U ||
      invalid_identity_config || invalid_topology_config ||
      (!config.remote_capability_grants.empty() &&
       !config.remote_capability_enabled) ||
      (!config.resource_query_grants.empty() &&
       !config.resource_management_enabled) ||
      (!config.network_enabled &&
       config.topology != RuntimeTopologyKind::FullMesh) ||
      (config.remote_capability_enabled &&
       (!config.identity_enabled || !config.network_enabled ||
        config.message_max_payload_bytes <
            UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V2 ||
        config.remote_capability_timeout_ns == 0U)) ||
      (config.resource_management_enabled &&
       (!config.identity_enabled || !config.network_enabled ||
        config.message_max_payload_bytes <
            UIM_CORE_RESOURCE_REQUIRED_MESSAGE_PAYLOAD_V1 ||
        config.resource_max_in_flight_per_device == 0U ||
        config.resource_response_capacity_per_device <
            config.resource_max_in_flight_per_device ||
        config.resource_cache_capacity_per_device == 0U ||
        config.resource_cache_ttl_ns == 0U ||
        config.resource_request_timeout_ns == 0U)) ||
      (config.task_management_enabled &&
       (!config.remote_capability_enabled || !config.resource_management_enabled ||
        config.task_capacity_per_device == 0U ||
        config.task_max_description_bytes == 0U ||
        config.task_capacity_per_device > UINT64_MAX -
            kSingleTimerAndOperation)) ||
      (config.network_enabled &&
       (config.network_packet_capacity == 0U ||
        config.network_session_generation == 0U ||
        config.network_packet_capacity >
            std::numeric_limits<std::size_t>::max() -
                config.device_count * 2U ||
        (config.network_duplicate_every_n != 0U &&
         config.network_packet_capacity < 2U) ||
        config.message_queue_capacity_per_core == 0U ||
        config.message_max_payload_bytes == 0U ||
      config.message_max_payload_bytes > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)) ||
      (config.routing_enabled &&
       (!config.network_enabled || !config.identity_enabled)) ||
      config.initial_time_ns >
          std::numeric_limits<std::uint64_t>::max() - config.period_ns ||
      config.device_count >
          std::numeric_limits<std::size_t>::max() / sizeof(void *))
    return RuntimeSessionStatus::InvalidArgument;

  for (std::size_t i = 0U; i < config.remote_capability_grants.size(); ++i) {
    const auto [caller, provider] = config.remote_capability_grants[i];
    if (caller >= config.device_count || provider >= config.device_count ||
        caller == provider)
      return RuntimeSessionStatus::InvalidArgument;
    for (std::size_t j = 0U; j < i; ++j)
      if (config.remote_capability_grants[j] == config.remote_capability_grants[i])
        return RuntimeSessionStatus::InvalidArgument;
  }
  for (std::size_t i = 0U; i < config.resource_query_grants.size(); ++i) {
    const auto [caller, peer] = config.resource_query_grants[i];
    if (caller >= config.device_count || peer >= config.device_count ||
        caller == peer) return RuntimeSessionStatus::InvalidArgument;
    for (std::size_t j = 0U; j < i; ++j) {
      const auto [prior_caller, prior_peer] = config.resource_query_grants[j];
      if ((caller == prior_caller && peer == prior_peer) ||
          (caller == prior_peer && peer == prior_caller))
        return RuntimeSessionStatus::InvalidArgument;
    }
  }

  try {
    config_ = config;
  } catch (...) {
    return RuntimeSessionStatus::Capacity;
  }
  counters_ = RuntimeSessionStats{};
  last_time_ns_ = config.initial_time_ns;
  energy_last_accounted_ns_ = config.initial_time_ns;
  sleep_metrics_ = RuntimeSleepMetrics{};
  metrics_absorbed_ = false;
  counters_.configured_devices = config.device_count;
  SimulationIdentityCredentials identity_credentials{};
  if (config.identity_enabled &&
      !make_simulation_credentials(&identity_credentials, config.device_count))
    return RuntimeSessionStatus::Capacity;
  try {
    const std::size_t scheduler_capacity = config.device_count * 2U +
        (config.network_enabled ? config.network_packet_capacity : 0U) +
        (config.identity_enabled ? 1U : 0U);
    des_ = std::make_unique<uim::sim::DesLoop>(
        config.initial_time_ns, scheduler_capacity);
    hal_ = std::make_unique<SimulationClockTimerHal>(
        des_->clock(), des_->scheduler(), config.device_count);
    providers_.reserve(config.device_count);
    hosts_.reserve(config.device_count);
    network_hosts_.reserve(config.device_count);
    if (config.network_enabled)
      network_ = std::make_unique<VirtualNetwork>(
          des_->scheduler(), config.network_latency_ns,
          config.network_packet_capacity, config.device_count,
          config.network_drop_every_n,
          config.network_duplicate_every_n,
          config.network_reorder_delay_ns);
    pending_service_.resize(config.device_count, 0U);
    host_faults_.resize(config.device_count, RuntimeHostStatus::Ok);
    hosts_stopped_.assign(config.device_count, 0U);
    sleep_states_.resize(config.device_count);
    energy_states_.resize(config.device_count);
    network_tx_seen_.resize(config.device_count, 0U);
    network_rx_seen_.resize(config.device_count, 0U);
  } catch (...) {
    clear_closed_resources();
    return RuntimeSessionStatus::Capacity;
  }
  opened_ = true;

  const std::uint64_t first_deadline =
      config.initial_time_ns + config.period_ns;
  for (std::size_t i = 0U; i < config.device_count; ++i) {
    const RuntimeDeviceConfig device_config = config.device_configs.empty()
        ? RuntimeDeviceConfig{true, config.initial_milli_celsius,
                              config.step_milli_celsius,
                              config.allocator_budget_bytes,
                              config.task_capacity_per_device}
        : config.device_configs[i];
    const std::uint64_t instance_ordinal = static_cast<std::uint64_t>(i) + 1U;
    VirtualTemperatureProviderConfig provider_config{};
    provider_config.provider_id = instance_ordinal;
    provider_config.capability_kind =
        device_config.environment_capability_kind;
    provider_config.operation_kind = operation_for_capability(
        device_config.environment_capability_kind);
    provider_config.request_code = request_code_for_capability(
        device_config.environment_capability_kind);
    provider_config.initial_milli_celsius =
        device_config.initial_milli_celsius;
    provider_config.step_milli_celsius = device_config.step_milli_celsius;
    try {
      providers_.push_back(std::make_unique<VirtualTemperatureProvider>(
          provider_config));
      RuntimeHostConfig host_config{};
      host_config.owner_key = instance_ordinal;
      host_config.time_domain_id = config.time_domain_id;
      host_config.epoch_id = config.epoch_id;
      host_config.allocator_budget_bytes =
          device_config.allocator_budget_bytes;
      host_config.first_deadline_ns = first_deadline;
      host_config.period_ns = config.period_ns;
      host_config.event_capacity = kHostEventCapacity;
      host_config.max_event_payload_bytes = kMaximumEventPayload;
      host_config.timer_capacity = kSingleTimerAndOperation +
          (config.task_management_enabled ? device_config.task_capacity : 0U);
      host_config.operation_capacity = kSingleTimerAndOperation;
      host_config.completion_capacity = kSingleTimerAndOperation;
      host_config.max_request_bytes = kRequestBytes;
      host_config.max_result_bytes = kResultBytes;
      host_config.max_timer_events_per_poll = kTimerEventsPerPoll;
      host_config.sample_capacity = config.sample_capacity_per_device;
      host_config.service_iteration_limit = kServiceIterations;
      host_config.operation_kind = provider_config.operation_kind;
      host_config.capability_kind = provider_config.capability_kind;
      host_config.provider_request_code = provider_config.request_code;
      host_config.periodic_sampling_enabled =
          device_config.temperature_provider_enabled &&
          provider_config.capability_kind ==
              UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
      host_config.temperature_provider_enabled =
          device_config.temperature_provider_enabled;
      host_config.messaging_enabled = config.network_enabled;
      /* Network locator uses a disjoint numeric namespace from local IDs. */
      host_config.network_address = kNetworkAddressBase + i;
      host_config.network_session_generation =
          config.network_session_generation;
      host_config.message_outbound_capacity =
          config.message_queue_capacity_per_core;
      host_config.message_inbound_capacity =
          config.message_queue_capacity_per_core;
      host_config.message_max_payload_bytes = config.routing_enabled
          ? UIM_CORE_MESSAGE_MAX_PAYLOAD_V1
          : config.message_max_payload_bytes;
      host_config.identity_enabled = config.identity_enabled;
      host_config.routing_enabled = config.routing_enabled;
      host_config.route_capacity = config.route_capacity_per_core;
      host_config.route_discovery_capacity =
          config.route_discovery_capacity_per_core;
      host_config.route_pending_capacity =
          config.route_pending_capacity_per_core;
      host_config.route_duplicate_capacity =
          config.route_duplicate_capacity_per_core;
      host_config.route_max_hops = config.route_max_hops;
      host_config.route_lease_ns = config.route_lease_ns;
      host_config.route_pending_timeout_ns = config.route_pending_timeout_ns;
      host_config.remote_capability_enabled =
          config.remote_capability_enabled;
      host_config.remote_capability_timeout_ns =
          config.remote_capability_timeout_ns;
      host_config.resource_management_enabled =
          config.resource_management_enabled;
      host_config.resource_max_in_flight =
          config.resource_max_in_flight_per_device;
      host_config.resource_response_capacity =
          config.resource_response_capacity_per_device;
      host_config.resource_cache_capacity =
          config.resource_cache_capacity_per_device;
      host_config.resource_cache_ttl_ns = config.resource_cache_ttl_ns;
      host_config.resource_request_timeout_ns =
          config.resource_request_timeout_ns;
      host_config.task_management_enabled = config.task_management_enabled;
      host_config.task_capacity = device_config.task_capacity;
      host_config.task_max_description_bytes =
          config.task_max_description_bytes;
      if (config.identity_enabled) {
        host_config.device_id = identity_credentials.devices[i].id;
        host_config.private_seed = identity_credentials.devices[i].seed;
        host_config.identity_hello_interval_ns =
            config.identity_hello_interval_ns;
        host_config.identity_neighbor_lease_ns =
            config.identity_neighbor_lease_ns;
        host_config.identity_max_neighbors = config.device_count - 1U;
        host_config.trusted_devices.reserve(config.device_count - 1U);
        for (std::size_t peer_index = 0U;
             peer_index < config.device_count; ++peer_index) {
          if (peer_index == i) continue;
          uim_identity_trusted_device_v1_t trusted{};
          std::copy(identity_credentials.devices[peer_index].id.begin(),
                    identity_credentials.devices[peer_index].id.end(),
                    trusted.device_id);
          std::copy(identity_credentials.devices[peer_index].public_key.begin(),
                    identity_credentials.devices[peer_index].public_key.end(),
                    trusted.public_key);
          host_config.trusted_devices.push_back(trusted);
        }
        for (const auto &[caller, provider] : config.remote_capability_grants) {
          if (provider != i) continue;
          uim_core_remote_capability_peer_v1_t allowed{};
          std::copy(identity_credentials.devices[caller].id.begin(),
                    identity_credentials.devices[caller].id.end(),
                    allowed.device_id);
          host_config.remote_capability_allowed_peers.push_back(allowed);
        }
        for (const auto &[left, right] : config.resource_query_grants) {
          const std::size_t peer_index = left == i ? right :
              (right == i ? left : config.device_count);
          if (peer_index >= config.device_count) continue;
          uim_core_resource_peer_v1_t allowed{};
          std::copy(identity_credentials.devices[peer_index].id.begin(),
                    identity_credentials.devices[peer_index].id.end(),
                    allowed.device_id);
          host_config.resource_allowed_peers.push_back(allowed);
        }
      }
      hosts_.push_back(std::make_unique<SimulationRuntimeHost>(
          *hal_, *providers_.back(), host_config));
      OPENSSL_cleanse(host_config.private_seed.data(),
                      host_config.private_seed.size());
    } catch (...) {
      (void)close();
      return RuntimeSessionStatus::Capacity;
    }

    const RuntimeHostStatus host_opened = hosts_.back()->open();
    if (host_opened != RuntimeHostStatus::Ok) {
      last_host_status_ = host_opened;
      (void)close();
      return map_host_status(host_opened);
    }
    ++counters_.cores_created;
    if (network_) {
      if (!network_->add_endpoint(kNetworkAddressBase + i,
                                  hosts_.back().get())) {
        (void)close();
        return RuntimeSessionStatus::Capacity;
      }
      network_hosts_.push_back(hosts_.back().get());
    }
  }

  if (!configure_network_topology()) {
    (void)close();
    return RuntimeSessionStatus::InvalidArgument;
  }

  for (const auto &host : hosts_) {
    const RuntimeHostStatus host_started = host->start();
    if (host_started != RuntimeHostStatus::Ok) {
      last_host_status_ = host_started;
      (void)close();
      return map_host_status(host_started);
    }
    ++counters_.cores_started;
  }
  if (config.identity_enabled) {
    uim_time_point_v1_t now{};
    now.struct_size = sizeof(now);
    now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    now.time_domain_id = config.time_domain_id;
    now.epoch_id = config.epoch_id;
    now.nanoseconds = config.initial_time_ns;
    for (std::size_t i = 0U; i < hosts_.size(); ++i) {
      charge_compute(i);
      const uim_status_t status = hosts_[i]->identity_poll(&now);
      if (status != UIM_OK) {
        (void)close();
        return RuntimeSessionStatus::HostError;
      }
    }
    const VirtualNetworkStatus pumped = pump_network();
    if (pumped != VirtualNetworkStatus::Ok &&
        pumped != VirtualNetworkStatus::Capacity) {
      (void)close();
      return RuntimeSessionStatus::Capacity;
    }
    if (config.identity_hello_interval_ns >
        std::numeric_limits<std::uint64_t>::max() - config.initial_time_ns) {
      (void)close();
      return RuntimeSessionStatus::InvalidArgument;
    }
    const auto scheduled = des_->scheduler().schedule(
        config.initial_time_ns + config.identity_hello_interval_ns, 0,
        kIdentityTickEvent, &identity_tick_token_);
    if (scheduled != uim::sim::SchedulerStatus::Ok) {
      (void)close();
      return RuntimeSessionStatus::Capacity;
    }
    identity_tick_scheduled_ = true;
  }
  return RuntimeSessionStatus::Ok;
}

RuntimeSessionStatus SimulationRuntimeSession::run_until(
    std::uint64_t end_ns, uim::sim::RunBoundary boundary,
    void* boundary_context, std::uint64_t safe_end_ns,
    bool safe_end_is_scenario_event) noexcept {
  if (!opened_ || !des_ || !hal_)
    return RuntimeSessionStatus::InvalidState;
  if (end_ns < des_->clock().now_ns())
    return RuntimeSessionStatus::ClockRegression;
  const VirtualNetworkStatus network_status = pump_network();
  if (network_status != VirtualNetworkStatus::Ok &&
      network_status != VirtualNetworkStatus::Capacity)
    return RuntimeSessionStatus::DispatchError;
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    if (pending_service_[i] == 0U || host_faults_[i] != RuntimeHostStatus::Capacity)
      continue;
    charge_compute(i);
    const RuntimeHostStatus status = hosts_[i]->service();
    if (status == RuntimeHostStatus::Ok) {
      pending_service_[i] = 0U;
      host_faults_[i] = RuntimeHostStatus::Ok;
    } else {
      host_faults_[i] = status;
      last_host_status_ = status;
      if (status == RuntimeHostStatus::HalError)
        return map_host_status(status);
    }
  }
  last_host_status_ = RuntimeHostStatus::Ok;
  const uim::sim::RunResult result = des_->run_until(
      end_ns, config_.max_events_per_run, &SimulationRuntimeSession::dispatch,
      this, boundary, boundary_context, safe_end_ns,
      safe_end_is_scenario_event);
  add_saturating(&counters_.events_dispatched,
                 static_cast<std::uint64_t>(result.events_dispatched));
  last_time_ns_ = des_->clock().now_ns();
  account_energy_until(last_time_ns_);
  switch (result.status) {
  case uim::sim::DesStatus::Ok:
    for (std::size_t i = 0U; i < host_faults_.size(); ++i) {
      const RuntimeHostStatus fault = host_faults_[i];
      if (fault != RuntimeHostStatus::Ok) {
        return map_host_status(fault);
      }
    }
    return RuntimeSessionStatus::Ok;
  case uim::sim::DesStatus::ClockRegression:
    return RuntimeSessionStatus::ClockRegression;
  case uim::sim::DesStatus::BudgetExhausted:
    return RuntimeSessionStatus::EventBudgetExhausted;
  case uim::sim::DesStatus::DispatchFailed:
    return map_host_status(last_host_status_);
  case uim::sim::DesStatus::Interrupted:
    return RuntimeSessionStatus::Busy;
  case uim::sim::DesStatus::InvalidArgument:
  case uim::sim::DesStatus::ReentrantCall:
  case uim::sim::DesStatus::StaleEvent:
  case uim::sim::DesStatus::Internal:
    return RuntimeSessionStatus::DispatchError;
  }
  return RuntimeSessionStatus::DispatchError;
}

RuntimeSessionStatus SimulationRuntimeSession::request_stop() noexcept {
  RuntimeSessionStatus result = RuntimeSessionStatus::Ok;
  if (!opened_)
    return RuntimeSessionStatus::InvalidState;
  for (const auto &host : hosts_) {
    const RuntimeHostStatus status = host->stop_periodic_source();
    if (status != RuntimeHostStatus::Ok) {
      last_host_status_ = status;
      return map_host_status(status);
    }
  }
  draining_ = true;
  if (network_ && !network_->empty()) return RuntimeSessionStatus::Busy;
  /* Keep the identity tick alive while bounded route work is pending. It
     drives delivery or expiry; quiescing first would strand that storage and
     make a later close permanently busy. The caller can advance DES time and
     retry request_stop(). */
  for (const auto &host : hosts_) {
    if (host->metrics().routing.pending_count != 0U)
      return RuntimeSessionStatus::Busy;
  }
  stopping_ = true;
  for (DeviceSleepState &state : sleep_states_) {
    if (!state.wake_scheduled) continue;
    if (des_->scheduler().cancel(state.wake_token) !=
        uim::sim::SchedulerStatus::Ok) {
      last_host_status_ = RuntimeHostStatus::HalError;
      return RuntimeSessionStatus::HostError;
    }
    state.wake_scheduled = false;
    state.wake_token = {};
  }
  if (identity_tick_scheduled_) {
    if (des_->scheduler().cancel(identity_tick_token_) !=
        uim::sim::SchedulerStatus::Ok) {
      last_host_status_ = RuntimeHostStatus::HalError;
      return RuntimeSessionStatus::HostError;
    }
    identity_tick_scheduled_ = false;
    identity_tick_token_ = {};
  }
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    const RuntimeHostStatus status = hosts_[i]->stop();
    if (status == RuntimeHostStatus::Ok) {
      if (hosts_stopped_[i] == 0U) {
        hosts_stopped_[i] = 1U;
        ++counters_.cores_stopped;
      }
      pending_service_[i] = 0U;
      continue;
    }
    last_host_status_ = status;
    if (status == RuntimeHostStatus::Busy)
      result = RuntimeSessionStatus::Busy;
    else if (result == RuntimeSessionStatus::Ok)
      result = map_host_status(status);
  }
  if (result == RuntimeSessionStatus::Ok)
    last_host_status_ = RuntimeHostStatus::Ok;
  return result;
}

std::uint64_t SimulationRuntimeSession::stop_drain_window_ns() const noexcept {
  if (!opened_) return 0U;
  if (draining_) {
    std::uint64_t service_period = config_.period_ns;
    if (config_.identity_enabled &&
        config_.identity_hello_interval_ns != 0U) {
      service_period = service_period == 0U
          ? config_.identity_hello_interval_ns
          : std::min(service_period, config_.identity_hello_interval_ns);
    }
    if (config_.route_pending_timeout_ns != 0U) {
      service_period = service_period == 0U
          ? config_.route_pending_timeout_ns
          : std::min(service_period, config_.route_pending_timeout_ns);
    }
    if (service_period == 0U) service_period = 1U;
    if (config_.device_count <= 3U) {
      return config_.identity_enabled &&
                     config_.route_pending_timeout_ns != 0U
          ? config_.route_pending_timeout_ns
          : service_period;
    }
    const std::uint64_t devices =
        static_cast<std::uint64_t>(config_.device_count);
    const std::uint64_t event_budget_per_tick =
        config_.max_events_per_run / (devices * 4U);
    const std::uint64_t ticks = event_budget_per_tick == 0U
        ? 1U : event_budget_per_tick;
    if (ticks > UINT64_MAX / service_period) return UINT64_MAX;
    std::uint64_t window = service_period * ticks;
    if (config_.route_pending_timeout_ns != 0U)
      window = std::min(window, config_.route_pending_timeout_ns);
    return window == 0U ? 1U : window;
  }
  if (config_.device_count <= 3U) return 1U;
  const std::uint64_t devices =
      static_cast<std::uint64_t>(config_.device_count);
  const std::uint64_t event_budget_per_tick =
      config_.max_events_per_run / (devices * 4U);
  const std::uint64_t ticks = event_budget_per_tick == 0U
      ? 1U : event_budget_per_tick;
  const std::uint64_t service_period = config_.period_ns;
  if (service_period == 0U || ticks == 0U) return 1U;
  if (ticks > UINT64_MAX / service_period) return UINT64_MAX;
  const std::uint64_t window = service_period * ticks;
  return window == 0U ? 1U : window;
}

RuntimeSessionStats SimulationRuntimeSession::stats() const noexcept {
  RuntimeSessionStats result = counters_;
  if (des_) {
    result.des_events_remaining = des_->scheduler().size();
    result.des_current_time_ns = des_->clock().now_ns();
    std::uint64_t next_event_time_ns = 0U;
    if (des_->scheduler().next_deadline(&next_event_time_ns) ==
        uim::sim::SchedulerStatus::Ok) {
      result.des_next_event_available = true;
      result.des_next_event_time_ns = next_event_time_ns;
    }
  }
  result.last_host_status = last_host_status_;
  if (network_)
    result.network = network_->metrics();
  if (metrics_absorbed_)
    return result;
  result.sleep = sleep_metrics_;
  for (std::size_t i = 0U; i < sleep_states_.size(); ++i) {
    if (sleep_states_[i].sleeping)
      add_saturating(&result.sleep.devices_sleeping, 1U);
    add_saturating(&result.virtual_energy.tx_uj,
                   energy_states_[i].metrics.tx_uj);
    add_saturating(&result.virtual_energy.rx_uj,
                   energy_states_[i].metrics.rx_uj);
    add_saturating(&result.virtual_energy.compute_uj,
                   energy_states_[i].metrics.compute_uj);
    add_saturating(&result.virtual_energy.idle_uj,
                   energy_states_[i].metrics.idle_uj);
    add_saturating(&result.virtual_energy.sleep_uj,
                   energy_states_[i].metrics.sleep_uj);
  }
  for (const auto &host : hosts_) {
    const RuntimeHostMetrics metrics = host->metrics();
    add_saturating(&result.provider_requests, metrics.provider_requests);
    add_saturating(&result.provider_responses, metrics.provider_responses);
    add_saturating(&result.completions_consumed,
                   metrics.completions_consumed);
    add_saturating(&result.external_completions_consumed,
                   metrics.completions_consumed);
    add_saturating(&result.internal_completions_consumed,
                   metrics.internal_completions_consumed);
    add_saturating(&result.samples_produced, metrics.samples_produced);
    add_saturating(&result.core_allocator_current_bytes,
                   metrics.core_allocator_current_bytes);
    add_saturating(&result.sum_core_allocator_peak_bytes,
                   metrics.core_allocator_peak_bytes);
  }
  return result;
}

void SimulationRuntimeSession::account_energy_until(
    std::uint64_t now_ns) noexcept {
  if (now_ns < energy_last_accounted_ns_) return;
  const std::uint64_t elapsed = now_ns - energy_last_accounted_ns_;
  if (elapsed == 0U) return;
  for (std::size_t i = 0U; i < energy_states_.size(); ++i) {
    DeviceEnergyState &state = energy_states_[i];
    if (i < sleep_states_.size() && sleep_states_[i].sleeping) {
      integrate_power_uw(config_.virtual_energy.sleep_power_uw, elapsed,
                         &state.sleep_fraction_numerator,
                         &state.metrics.sleep_uj);
    } else {
      integrate_power_uw(config_.virtual_energy.idle_power_uw, elapsed,
                         &state.idle_fraction_numerator,
                         &state.metrics.idle_uj);
    }
  }
  energy_last_accounted_ns_ = now_ns;
}

void SimulationRuntimeSession::sync_network_energy() noexcept {
  if (!network_) return;
  for (std::size_t i = 0U; i < energy_states_.size(); ++i) {
    VirtualNetworkEndpointMetrics endpoint{};
    if (!network_->endpoint_metrics(kNetworkAddressBase + i, &endpoint))
      continue;
    const std::uint64_t tx_delta = endpoint.transmitted_frames >=
            network_tx_seen_[i]
        ? endpoint.transmitted_frames - network_tx_seen_[i] : 0U;
    const std::uint64_t rx_delta = endpoint.received_frames >=
            network_rx_seen_[i]
        ? endpoint.received_frames - network_rx_seen_[i] : 0U;
    add_saturating(&energy_states_[i].metrics.tx_uj,
        multiply_saturating(config_.virtual_energy.tx_uj_per_frame, tx_delta));
    add_saturating(&energy_states_[i].metrics.rx_uj,
        multiply_saturating(
            config_.virtual_energy.rx_uj_per_delivered_frame, rx_delta));
    network_tx_seen_[i] = endpoint.transmitted_frames;
    network_rx_seen_[i] = endpoint.received_frames;
  }
}

void SimulationRuntimeSession::charge_compute(std::size_t device_index) noexcept {
  if (device_index >= energy_states_.size()) return;
  add_saturating(&energy_states_[device_index].metrics.compute_uj,
                 config_.virtual_energy.compute_uj_per_host_service);
}

bool SimulationRuntimeSession::sleep_is_safe(
    std::size_t device_index, std::uint64_t now_ns) const noexcept {
  if (device_index >= hosts_.size() || !config_.identity_enabled)
    return false;
  std::array<std::array<unsigned char, kMaximumDevices>, kMaximumDevices>
      adjacent{};
  std::array<std::size_t, kMaximumDevices> candidate_neighbors{};
  std::array<std::size_t, kMaximumDevices> queue{};
  std::array<unsigned char, kMaximumDevices> visited{};
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = now_ns;

  /* Build a bounded view from each Core's own authenticated neighbor list.
     This deliberately does not inspect VirtualNetwork links or configured
     topology; asymmetric or unmapped observations conservatively veto sleep. */
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    std::uint64_t count = 0U;
    if (hosts_[i]->identity_neighbor_count(&now, &count) != UIM_OK)
      return false;
    for (std::uint64_t n = 0U; n < count; ++n) {
      uim_core_identity_neighbor_v1_t neighbor{};
      neighbor.struct_size = sizeof(neighbor);
      neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
      if (hosts_[i]->identity_neighbor_at(&now, n, &neighbor) != UIM_OK)
        return false;
      std::size_t peer_index = hosts_.size();
      for (std::size_t j = 0U; j < hosts_.size(); ++j) {
        if (std::memcmp(hosts_[j]->device_id().data(), neighbor.device_id,
                        UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0) {
          peer_index = j;
          break;
        }
      }
      if (peer_index == hosts_.size() || peer_index == i) return false;
      adjacent[i][peer_index] = 1U;
    }
  }

  std::size_t neighbor_count = 0U;
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    if (adjacent[device_index][i] == 0U) continue;
    if (adjacent[i][device_index] == 0U || sleep_states_[i].sleeping)
      return false;
    candidate_neighbors[neighbor_count++] = i;
  }
  if (neighbor_count == 0U) return true;
  if (neighbor_count == 1U) {
    const std::size_t peer = candidate_neighbors[0U];
    for (std::size_t alternate = 0U; alternate < hosts_.size(); ++alternate) {
      if (alternate == device_index || alternate == peer ||
          sleep_states_[alternate].sleeping)
        continue;
      if (adjacent[peer][alternate] != 0U &&
          adjacent[alternate][peer] != 0U)
        return true;
    }
    return false;
  }

  std::size_t head = 0U;
  std::size_t tail = 0U;
  const std::size_t origin = candidate_neighbors[0U];
  visited[origin] = 1U;
  queue[tail++] = origin;
  while (head < tail) {
    const std::size_t current = queue[head++];
    for (std::size_t next = 0U; next < hosts_.size(); ++next) {
      if (next == device_index || visited[next] != 0U ||
          adjacent[current][next] == 0U || adjacent[next][current] == 0U ||
          sleep_states_[next].sleeping)
        continue;
      visited[next] = 1U;
      queue[tail++] = next;
    }
  }
  for (std::size_t i = 1U; i < neighbor_count; ++i)
    if (visited[candidate_neighbors[i]] == 0U) return false;
  return true;
}

RuntimeSessionResourceMetrics
SimulationRuntimeSession::resource_metrics() const noexcept {
  RuntimeSessionResourceMetrics result{};
  const RuntimeSessionStats current = stats();
  result.core_allocator_current_bytes = current.core_allocator_current_bytes;
  result.core_allocator_peak_sum_bytes =
      current.sum_core_allocator_peak_bytes;
  for (const auto &host : hosts_)
    add_saturating(&result.host_owned_storage_bytes,
                   host->owned_storage_bytes());
  if (des_)
    result.des_owned_storage_bytes = des_->owned_storage_bytes();
  if (hal_)
    result.hal_owned_storage_bytes = hal_->owned_storage_bytes();
  if (network_)
    result.virtual_network_owned_storage_bytes =
        network_->owned_storage_bytes();

  result.other_owned_storage_bytes = static_cast<std::uint64_t>(sizeof(*this));
  const auto add_capacity = [](std::uint64_t *total, std::size_t count,
                               std::size_t item_size) {
    if (item_size != 0U && count >
            std::numeric_limits<std::uint64_t>::max() / item_size) {
      *total = std::numeric_limits<std::uint64_t>::max();
      return;
    }
    add_saturating(total, static_cast<std::uint64_t>(count) *
                              static_cast<std::uint64_t>(item_size));
  };
  add_capacity(&result.other_owned_storage_bytes, providers_.capacity(),
               sizeof(std::unique_ptr<VirtualTemperatureProvider>));
  add_capacity(&result.other_owned_storage_bytes, hosts_.capacity(),
               sizeof(std::unique_ptr<SimulationRuntimeHost>));
  add_capacity(&result.other_owned_storage_bytes, network_hosts_.capacity(),
               sizeof(SimulationRuntimeHost *));
  add_capacity(&result.other_owned_storage_bytes, pending_service_.capacity(),
               sizeof(unsigned char));
  add_capacity(&result.other_owned_storage_bytes, host_faults_.capacity(),
               sizeof(RuntimeHostStatus));
  add_capacity(&result.other_owned_storage_bytes, sleep_states_.capacity(),
               sizeof(DeviceSleepState));
  add_capacity(&result.other_owned_storage_bytes, energy_states_.capacity(),
               sizeof(DeviceEnergyState));
  add_capacity(&result.other_owned_storage_bytes, network_tx_seen_.capacity(),
               sizeof(std::uint64_t));
  add_capacity(&result.other_owned_storage_bytes, network_rx_seen_.capacity(),
               sizeof(std::uint64_t));
  add_capacity(&result.other_owned_storage_bytes,
               config_.remote_capability_grants.capacity(),
               sizeof(std::pair<std::size_t, std::size_t>));
  add_capacity(&result.other_owned_storage_bytes,
               config_.resource_query_grants.capacity(),
               sizeof(std::pair<std::size_t, std::size_t>));
  add_capacity(&result.other_owned_storage_bytes,
               config_.topology_links.capacity(),
               sizeof(std::pair<std::size_t, std::size_t>));
  add_capacity(&result.other_owned_storage_bytes, providers_.size(),
               sizeof(VirtualTemperatureProvider));

  std::uint64_t total = result.core_allocator_peak_sum_bytes;
  add_saturating(&total, result.host_owned_storage_bytes);
  add_saturating(&total, result.des_owned_storage_bytes);
  add_saturating(&total, result.hal_owned_storage_bytes);
  add_saturating(&total, result.virtual_network_owned_storage_bytes);
  add_saturating(&total, result.other_owned_storage_bytes);
  result.accounted_owned_storage_bytes = total;
  return result;
}

bool SimulationRuntimeSession::host_status(
    std::uint64_t owner_key, RuntimeHostStatus *out) const noexcept {
  if (out == nullptr || owner_key == 0U)
    return false;
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    if (hosts_[i]->owner_key() != owner_key)
      continue;
    *out = host_faults_[i];
    return true;
  }
  return false;
}

RuntimeSessionStatus SimulationRuntimeSession::retry_host(
    std::uint64_t owner_key) noexcept {
  if (!opened_ || owner_key == 0U)
    return RuntimeSessionStatus::InvalidState;
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    if (hosts_[i]->owner_key() != owner_key)
      continue;
    if (host_faults_[i] == RuntimeHostStatus::Ok)
      return RuntimeSessionStatus::InvalidState;
    charge_compute(i);
    const RuntimeHostStatus status = hosts_[i]->service();
    if (status == RuntimeHostStatus::Ok) {
      host_faults_[i] = RuntimeHostStatus::Ok;
      pending_service_[i] = 0U;
      last_host_status_ = RuntimeHostStatus::Ok;
      return RuntimeSessionStatus::Ok;
    }
    host_faults_[i] = status;
    pending_service_[i] = status == RuntimeHostStatus::Capacity ? 1U : 0U;
    last_host_status_ = status;
    return map_host_status(status);
  }
  return RuntimeSessionStatus::InvalidArgument;
}

bool SimulationRuntimeSession::device_metrics(
    std::size_t device_index, RuntimeHostMetrics *out) const noexcept {
  if (out == nullptr || device_index >= hosts_.size())
    return false;
  *out = hosts_[device_index]->metrics();
  return true;
}

RuntimeSessionStatus SimulationRuntimeSession::send_message(
    std::size_t source_device, std::size_t destination_device,
    std::uint32_t message_type, const void *payload,
    std::uint64_t payload_size) noexcept {
  if (!opened_ || stopping_ || !network_ || source_device >= hosts_.size() ||
      destination_device >= hosts_.size() || source_device == destination_device)
    return RuntimeSessionStatus::InvalidArgument;
  if (!network_->endpoint_online(kNetworkAddressBase + source_device) ||
      (!config_.routing_enabled &&
       !network_->endpoint_online(kNetworkAddressBase + destination_device)))
    return RuntimeSessionStatus::NotNeighbor;
  const std::uint64_t now = des_->clock().now_ns();
  if (config_.identity_enabled) {
    uim_time_point_v1_t point{};
    point.struct_size = sizeof(point);
    point.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    point.time_domain_id = config_.time_domain_id;
    point.epoch_id = config_.epoch_id;
    point.nanoseconds = now;
    charge_compute(source_device);
    const uim_status_t polled = hosts_[source_device]->identity_poll(&point);
    if (polled != UIM_OK)
      return polled == UIM_CORE_RUNTIME_ERR_QUEUE_FULL
                 ? RuntimeSessionStatus::Capacity
                 : RuntimeSessionStatus::HostError;
  }
  if (config_.network_latency_ns >
          std::numeric_limits<std::uint64_t>::max() - now ||
      config_.network_reorder_delay_ns >
          std::numeric_limits<std::uint64_t>::max() - now -
              config_.network_latency_ns)
    return RuntimeSessionStatus::InvalidArgument;
  uim_core_message_id_v1_t id{};
  const uim_status_t status = config_.routing_enabled
      ? hosts_[source_device]->send_routed_message(
            hosts_[destination_device]->device_id().data(), message_type,
            payload, payload_size, &id)
      : hosts_[source_device]->send_message(
            kNetworkAddressBase + destination_device, message_type,
            payload, payload_size, &id);
  if (status == UIM_OK) {
    if (config_.routing_enabled) {
      /* A routed send creates bounded route work in the Core. Run one normal
         Host service turn now so that Poll can arm its DES wake for that work;
         otherwise it can sit behind the unrelated periodic identity tick. */
      charge_compute(source_device);
      const RuntimeHostStatus serviced = hosts_[source_device]->service();
      if (serviced == RuntimeHostStatus::Capacity) {
        pending_service_[source_device] = 1U;
        host_faults_[source_device] = RuntimeHostStatus::Capacity;
        last_host_status_ = RuntimeHostStatus::Capacity;
      } else if (serviced != RuntimeHostStatus::Ok) {
        host_faults_[source_device] = serviced;
        last_host_status_ = serviced;
        return RuntimeSessionStatus::HostError;
      }
      const VirtualNetworkStatus pumped = pump_network();
      if (pumped != VirtualNetworkStatus::Ok &&
          pumped != VirtualNetworkStatus::Capacity) {
        last_host_status_ = RuntimeHostStatus::HalError;
        return RuntimeSessionStatus::DispatchError;
      }
    }
    return RuntimeSessionStatus::Ok;
  }
  if (status == UIM_CORE_RUNTIME_ERR_QUEUE_FULL)
    return RuntimeSessionStatus::Capacity;
  if (status == UIM_ERR_BUSY)
    return RuntimeSessionStatus::Capacity;
  if (status == UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR)
    return RuntimeSessionStatus::NotNeighbor;
  return status == UIM_ERR_INVALID_ARGUMENT
             ? RuntimeSessionStatus::InvalidArgument
             : RuntimeSessionStatus::HostError;
}

uim_status_t SimulationRuntimeSession::receive_message(
    std::size_t device_index, uim_core_message_view_v1_t *out_view,
    void *payload, std::uint64_t payload_capacity,
    std::uint64_t *out_required) noexcept {
  if (!opened_ || !network_ || device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->receive_message(out_view, payload,
                                                payload_capacity, out_required);
}

uim_status_t SimulationRuntimeSession::identity_neighbor_count(
    std::size_t device_index, std::uint64_t *out_count) const noexcept {
  if (!opened_ || !config_.identity_enabled || device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  return hosts_[device_index]->identity_neighbor_count(&now, out_count);
}

uim_status_t SimulationRuntimeSession::identity_neighbor_at(
    std::size_t device_index, std::uint64_t index,
    uim_core_identity_neighbor_v1_t *out_neighbor) const noexcept {
  if (!opened_ || !config_.identity_enabled || device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  return hosts_[device_index]->identity_neighbor_at(&now, index, out_neighbor);
}

uim_status_t SimulationRuntimeSession::capability_count(
    std::size_t device_index, std::uint64_t *out_count) const noexcept {
  if (!opened_ || device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->capability_count(out_count);
}

uim_status_t SimulationRuntimeSession::capability_at(
    std::size_t device_index, std::uint64_t index,
    uim_capability_id_v1_t *out_id,
    uim_capability_view_v1_t *out_view) const noexcept {
  if (!opened_ || device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->capability_at(index, out_id, out_view);
}

uim_status_t SimulationRuntimeSession::remote_capability_query(
    std::size_t caller_device, std::size_t provider_device,
    std::uint32_t cursor, std::uint64_t *out_request_id) noexcept {
  if (!opened_ || !config_.remote_capability_enabled || !network_ ||
      caller_device >= hosts_.size() || provider_device >= hosts_.size() ||
      caller_device == provider_device || out_request_id == nullptr)
    return UIM_ERR_INVALID_ARGUMENT;
  if (sleep_states_[caller_device].sleeping ||
      !network_->endpoint_online(kNetworkAddressBase + caller_device))
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  charge_compute(caller_device);
  const uim_status_t poll = hosts_[caller_device]->identity_poll(&now);
  if (poll != UIM_OK) return poll;
  std::uint64_t count = 0U;
  const uim_status_t count_status =
      hosts_[caller_device]->identity_neighbor_count(&now, &count);
  if (count_status != UIM_OK) return count_status;
  if (config_.routing_enabled) {
    const auto &peer_id = hosts_[provider_device]->device_id();
    const uim_status_t queued = hosts_[caller_device]->remote_capability_query(
        peer_id.data(), cursor, &now, out_request_id);
    if (queued != UIM_OK) return queued;
    charge_compute(caller_device);
    const RuntimeHostStatus serviced = hosts_[caller_device]->service();
    return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
  }
  for (std::uint64_t i = 0U; i < count; ++i) {
    uim_core_identity_neighbor_v1_t neighbor{};
    neighbor.struct_size = sizeof(neighbor);
    neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
    const uim_status_t status = hosts_[caller_device]->identity_neighbor_at(
        &now, i, &neighbor);
    if (status != UIM_OK) return status;
    if (neighbor.transport_address == kNetworkAddressBase + provider_device) {
      const uim_status_t queued = hosts_[caller_device]->remote_capability_query(
          neighbor.device_id, cursor, &now, out_request_id);
      if (queued != UIM_OK) return queued;
      charge_compute(caller_device);
      const RuntimeHostStatus serviced = hosts_[caller_device]->service();
      return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
    }
  }
  return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
}

uim_status_t SimulationRuntimeSession::remote_capability_invoke(
    std::size_t caller_device,
    const uim_remote_capability_reference_v1_t *reference,
    std::uint32_t operation_kind, std::uint64_t *out_request_id) noexcept {
  if (!opened_ || !config_.remote_capability_enabled || caller_device >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  if (network_ && (sleep_states_[caller_device].sleeping ||
      !network_->endpoint_online(kNetworkAddressBase + caller_device)))
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  charge_compute(caller_device);
  const uim_status_t poll = hosts_[caller_device]->identity_poll(&now);
  if (poll != UIM_OK) return poll;
  const uim_status_t queued = hosts_[caller_device]->remote_capability_invoke(
      reference, operation_kind, &now, out_request_id);
  if (queued != UIM_OK) return queued;
  charge_compute(caller_device);
  const RuntimeHostStatus serviced = hosts_[caller_device]->service();
  return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
}

uim_status_t SimulationRuntimeSession::remote_capability_retry(
    std::size_t caller_device, std::uint64_t request_id) noexcept {
  if (!opened_ || !config_.remote_capability_enabled || caller_device >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  if (network_ && (sleep_states_[caller_device].sleeping ||
      !network_->endpoint_online(kNetworkAddressBase + caller_device)))
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  const uim_status_t queued =
      hosts_[caller_device]->remote_capability_retry(request_id, &now);
  if (queued != UIM_OK) return queued;
  charge_compute(caller_device);
  const RuntimeHostStatus serviced = hosts_[caller_device]->service();
  return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
}

uim_status_t SimulationRuntimeSession::remote_capability_response_next(
    std::size_t device_index,
    uim_core_remote_capability_response_v1_t *out) noexcept {
  if (!opened_ || !config_.remote_capability_enabled || device_index >= hosts_.size() ||
      out == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (out->struct_size == 0U) {
    out->struct_size = sizeof(*out);
    out->abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
  }
  return hosts_[device_index]->remote_capability_response_next(out);
}

uim_status_t SimulationRuntimeSession::remote_capability_cache_count(
    std::size_t device_index, std::uint64_t *out_count) const noexcept {
  if (!opened_ || !config_.remote_capability_enabled ||
      device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  return hosts_[device_index]->remote_capability_cache_count(&now, out_count);
}

uim_status_t SimulationRuntimeSession::remote_capability_cache_at(
    std::size_t device_index, std::uint64_t index,
    uim_core_remote_capability_cache_entry_v1_t *out_entry) const noexcept {
  if (!opened_ || !config_.remote_capability_enabled ||
      device_index >= hosts_.size() || out_entry == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (out_entry->struct_size == 0U) {
    out_entry->struct_size = sizeof(*out_entry);
    out_entry->abi_version = UIM_CORE_REMOTE_CAPABILITY_CACHE_ABI_VERSION_1;
    out_entry->reference.struct_size = sizeof(out_entry->reference);
    out_entry->reference.abi_version =
        UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
  }
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  return hosts_[device_index]->remote_capability_cache_at(&now, index,
                                                           out_entry);
}

uim_status_t SimulationRuntimeSession::resource_snapshot(
    std::size_t device_index,
    uim_core_resource_snapshot_v1_t *out_snapshot) const noexcept {
  if (!opened_ || !config_.resource_management_enabled ||
      device_index >= hosts_.size() || out_snapshot == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (out_snapshot->struct_size == 0U) {
    out_snapshot->struct_size = sizeof(*out_snapshot);
    out_snapshot->abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
  }
  return hosts_[device_index]->resource_snapshot(out_snapshot);
}

uim_status_t SimulationRuntimeSession::resource_query(
    std::size_t caller_device, std::size_t peer_device,
    std::uint64_t *out_request_id) noexcept {
  if (!opened_ || !config_.resource_management_enabled ||
      caller_device >= hosts_.size() || peer_device >= hosts_.size() ||
      caller_device == peer_device || out_request_id == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (sleep_states_[caller_device].sleeping ||
      !network_->endpoint_online(kNetworkAddressBase + caller_device))
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  const auto &peer_id = hosts_[peer_device]->device_id();
  const uim_status_t queued = hosts_[caller_device]->resource_query(
      peer_id.data(), out_request_id);
  if (queued != UIM_OK) return queued;
  charge_compute(caller_device);
  const RuntimeHostStatus serviced = hosts_[caller_device]->service();
  return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
}

uim_status_t SimulationRuntimeSession::resource_response_next(
    std::size_t device_index, uim_core_resource_response_v1_t *out) noexcept {
  if (!opened_ || !config_.resource_management_enabled ||
      device_index >= hosts_.size() || out == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (out->struct_size == 0U) {
    out->struct_size = sizeof(*out);
    out->abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
  }
  return hosts_[device_index]->resource_response_next(out);
}

uim_status_t SimulationRuntimeSession::resource_cache_count(
    std::size_t device_index, std::uint64_t *out_count) const noexcept {
  if (!opened_ || !config_.resource_management_enabled ||
      device_index >= hosts_.size() || out_count == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->resource_cache_count(out_count);
}

uim_status_t SimulationRuntimeSession::resource_cache_at(
    std::size_t device_index, std::uint64_t index,
    uim_core_resource_cache_entry_v1_t *out_entry) const noexcept {
  if (!opened_ || !config_.resource_management_enabled ||
      device_index >= hosts_.size() || out_entry == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (out_entry->struct_size == 0U) {
    out_entry->struct_size = sizeof(*out_entry);
    out_entry->abi_version = UIM_CORE_RESOURCE_CACHE_ABI_VERSION_1;
  }
  return hosts_[device_index]->resource_cache_at(index, out_entry);
}

uim_status_t SimulationRuntimeSession::task_submit(std::size_t device_index,
    const uim_task_descriptor_v1_t *descriptor, uim_task_id_v1_t *out) noexcept {
  if (!opened_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || descriptor == nullptr || out == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->task_submit(descriptor, out);
}

uim_status_t SimulationRuntimeSession::task_query(std::size_t device_index,
    const uim_task_id_v1_t *id, uim_task_view_v1_t *out) const noexcept {
  if (!opened_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || id == nullptr || out == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->task_query(id, out);
}

uim_status_t SimulationRuntimeSession::task_assign_remote(
    std::size_t device_index, const uim_task_id_v1_t *id,
    uim_task_assignment_v1_t *out) noexcept {
  if (!opened_ || stopping_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || id == nullptr || out == nullptr)
    return UIM_ERR_INVALID_STATE;
  if (sleep_states_[device_index].sleeping ||
      !network_->endpoint_online(kNetworkAddressBase + device_index))
    return UIM_CORE_IDENTITY_ERR_NOT_NEIGHBOR;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  const uim_status_t identity_status =
      hosts_[device_index]->identity_poll(&now);
  if (identity_status != UIM_OK) return identity_status;
  const uim_status_t assigned = hosts_[device_index]->task_assign_remote(id, out);
  if (assigned != UIM_OK) return assigned;
  charge_compute(device_index);
  const RuntimeHostStatus serviced = hosts_[device_index]->service();
  return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
}

uim_status_t SimulationRuntimeSession::task_assignment_query(
    std::size_t device_index, const uim_task_id_v1_t *id,
    uim_task_assignment_v1_t *out) const noexcept {
  if (!opened_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || id == nullptr || out == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->task_assignment_query(id, out);
}

uim_status_t SimulationRuntimeSession::task_cancel(
    std::size_t device_index, const uim_task_id_v1_t *id) noexcept {
  if (!opened_ || stopping_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || id == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->task_cancel(id);
}

uim_status_t SimulationRuntimeSession::task_result_consume(
    std::size_t device_index, const uim_task_id_v1_t *id, void *result,
    std::uint64_t capacity, std::uint64_t *required) noexcept {
  if (!opened_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || id == nullptr || required == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->task_result_consume(id, result, capacity, required);
}

uim_status_t SimulationRuntimeSession::task_release(
    std::size_t device_index, const uim_task_id_v1_t *id) noexcept {
  if (!opened_ || !config_.task_management_enabled ||
      device_index >= hosts_.size() || id == nullptr)
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->task_release(id);
}

uim_status_t SimulationRuntimeSession::receive_authenticated_message(
    std::size_t device_index,
    uim_core_authenticated_message_view_v1_t *out_view, void *payload,
    std::uint64_t payload_capacity, std::uint64_t *out_required) noexcept {
  if (!opened_ || !config_.identity_enabled || device_index >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  return hosts_[device_index]->receive_authenticated_message(
      out_view, payload, payload_capacity, out_required);
}

bool SimulationRuntimeSession::set_link(std::size_t source_device,
                                        std::size_t destination_device,
                                        bool connected) noexcept {
  if (!opened_ || stopping_ || !network_ ||
      source_device >= hosts_.size() ||
      destination_device >= hosts_.size())
    return false;
  if (!network_->set_link(kNetworkAddressBase + source_device,
                          kNetworkAddressBase + destination_device,
                          connected))
    return false;
  if (!connected || !config_.identity_enabled) return true;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  /* A newly usable directed link is not proof that both endpoints have a
     current authenticated lease. Have each live endpoint announce itself;
     each Hello still travels only over configured links and is authenticated
     by the Core identity layer. Sleeping/offline endpoints recover on wake. */
  const auto wake_identity = [this, &now](std::size_t device) noexcept {
    if (device >= hosts_.size() || sleep_states_[device].sleeping ||
        !network_->endpoint_online(kNetworkAddressBase + device))
      return UIM_OK;
    const uim_status_t identity = hosts_[device]->identity_wake(&now);
    if (identity != UIM_OK &&
        identity != UIM_CORE_RUNTIME_ERR_QUEUE_FULL) {
      host_faults_[device] = RuntimeHostStatus::CoreError;
      last_host_status_ = RuntimeHostStatus::CoreError;
    }
    return identity;
  };
  const uim_status_t source_identity = wake_identity(source_device);
  const uim_status_t destination_identity = wake_identity(destination_device);
  if ((source_identity != UIM_OK &&
       source_identity != UIM_CORE_RUNTIME_ERR_QUEUE_FULL) ||
      (destination_identity != UIM_OK &&
       destination_identity != UIM_CORE_RUNTIME_ERR_QUEUE_FULL))
    return false;
  const VirtualNetworkStatus pumped = pump_network();
  if (pumped != VirtualNetworkStatus::Ok &&
      pumped != VirtualNetworkStatus::Capacity) {
    last_host_status_ = RuntimeHostStatus::HalError;
    return false;
  }
  return true;
}

bool SimulationRuntimeSession::set_device_network_online(
    std::size_t device_index, bool online) noexcept {
  if (!opened_ || stopping_ || !network_ || device_index >= hosts_.size())
    return false;
  if (sleep_states_[device_index].sleeping) return false;
  if (!network_->set_endpoint_online(kNetworkAddressBase + device_index,
                                     online))
    return false;
  if (!online || !config_.identity_enabled) return true;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  const auto wake_identity = [this, &now](std::size_t device) noexcept {
    if (device >= hosts_.size() || sleep_states_[device].sleeping ||
        !network_->endpoint_online(kNetworkAddressBase + device))
      return UIM_OK;
    const uim_status_t status = hosts_[device]->identity_wake(&now);
    if (status != UIM_OK &&
        status != UIM_CORE_RUNTIME_ERR_QUEUE_FULL) {
      host_faults_[device] = RuntimeHostStatus::CoreError;
      last_host_status_ = RuntimeHostStatus::CoreError;
    }
    return status;
  };
  const uim_status_t local = wake_identity(device_index);
  if (local != UIM_OK && local != UIM_CORE_RUNTIME_ERR_QUEUE_FULL)
    return false;
  const std::size_t peer_count =
      network_->direct_peer_count(kNetworkAddressBase + device_index);
  for (std::size_t peer = 0U; peer < peer_count; ++peer) {
    std::uint64_t address = 0U;
    if (!network_->direct_peer_at(kNetworkAddressBase + device_index, peer,
                                  &address) ||
        address < kNetworkAddressBase ||
        address - kNetworkAddressBase >= hosts_.size())
      continue;
    const uim_status_t status = wake_identity(static_cast<std::size_t>(
        address - kNetworkAddressBase));
    if (status != UIM_OK && status != UIM_CORE_RUNTIME_ERR_QUEUE_FULL)
      return false;
  }
  const VirtualNetworkStatus pumped = pump_network();
  return pumped == VirtualNetworkStatus::Ok ||
         pumped == VirtualNetworkStatus::Capacity;
}

bool SimulationRuntimeSession::device_network_online(
    std::size_t device_index, bool *out_online) const noexcept {
  if (!opened_ || !network_ || device_index >= hosts_.size() ||
      out_online == nullptr)
    return false;
  *out_online = network_->endpoint_online(kNetworkAddressBase + device_index);
  return true;
}

bool SimulationRuntimeSession::network_direct_peer_at(
    std::size_t device_index, std::size_t index,
    std::size_t *out_peer_device) const noexcept {
  std::uint64_t address = 0U;
  if (!opened_ || !network_ || !out_peer_device || device_index >= hosts_.size() ||
      !network_->direct_peer_at(kNetworkAddressBase + device_index, index,
                                &address) ||
      address < kNetworkAddressBase || address - kNetworkAddressBase >= hosts_.size())
    return false;
  *out_peer_device = static_cast<std::size_t>(address - kNetworkAddressBase);
  return true;
}

bool SimulationRuntimeSession::network_direct_peer_count(
    std::size_t device_index, std::size_t *out_count) const noexcept {
  if (!opened_ || !network_ || out_count == nullptr ||
      device_index >= hosts_.size())
    return false;
  *out_count = network_->direct_peer_count(kNetworkAddressBase + device_index);
  return true;
}

RuntimeSessionStatus SimulationRuntimeSession::request_device_sleep(
    std::size_t device_index, std::uint64_t duration_ns) noexcept {
  if (!opened_ || stopping_ || !network_ || !config_.identity_enabled)
    return RuntimeSessionStatus::InvalidState;
  if (device_index >= hosts_.size() || duration_ns == 0U)
    return RuntimeSessionStatus::InvalidArgument;
  DeviceSleepState &state = sleep_states_[device_index];
  if (state.sleeping || state.wake_scheduled ||
      host_faults_[device_index] != RuntimeHostStatus::Ok)
    return RuntimeSessionStatus::InvalidState;
  if (!network_->endpoint_online(kNetworkAddressBase + device_index) ||
      !network_->endpoint_membership_generation_has_room(
          kNetworkAddressBase + device_index, 2U))
    return RuntimeSessionStatus::Capacity;
  const std::uint64_t now_ns = des_->clock().now_ns();
  if (duration_ns > std::numeric_limits<std::uint64_t>::max() - now_ns ||
      state.generation >= kSleepGenerationMask)
    return RuntimeSessionStatus::InvalidArgument;
  add_saturating(&sleep_metrics_.requests, 1U);
  account_energy_until(now_ns);
  if (!sleep_is_safe(device_index, now_ns)) {
    add_saturating(&sleep_metrics_.vetoes, 1U);
    return RuntimeSessionStatus::Busy;
  }

  const std::uint32_t generation = state.generation + 1U;
  const std::uint64_t event_key = kSleepEvent |
      (static_cast<std::uint64_t>(generation) << 32U) |
      static_cast<std::uint64_t>(device_index);
  uim::sim::EventToken token{};
  if (des_->scheduler().schedule(now_ns + duration_ns, 0U, event_key,
                                 &token) != uim::sim::SchedulerStatus::Ok)
    return RuntimeSessionStatus::Capacity;
  if (!network_->set_endpoint_online(kNetworkAddressBase + device_index,
                                     false)) {
    if (des_->scheduler().cancel(token) != uim::sim::SchedulerStatus::Ok) {
      state.generation = generation;
      state.wake_scheduled = true;
      state.wake_token = token;
      return RuntimeSessionStatus::HostError;
    }
    return RuntimeSessionStatus::Capacity;
  }
  state.generation = generation;
  state.sleeping = true;
  state.wake_scheduled = true;
  state.wake_token = token;
  add_saturating(&sleep_metrics_.approvals, 1U);
  add_saturating(&sleep_metrics_.commits, 1U);
  return RuntimeSessionStatus::Ok;
}

bool SimulationRuntimeSession::device_sleeping(
    std::size_t device_index, bool *out_sleeping) const noexcept {
  if (!opened_ || out_sleeping == nullptr ||
      device_index >= sleep_states_.size())
    return false;
  *out_sleeping = sleep_states_[device_index].sleeping;
  return true;
}

bool SimulationRuntimeSession::device_virtual_energy(
    std::size_t device_index,
    RuntimeVirtualEnergyMetrics *out_metrics) const noexcept {
  if (!opened_ || out_metrics == nullptr ||
      device_index >= energy_states_.size())
    return false;
  *out_metrics = energy_states_[device_index].metrics;
  return true;
}

bool SimulationRuntimeSession::take_sample(
    std::size_t device_index, TemperatureSample *out) noexcept {
  return device_index < hosts_.size() &&
         hosts_[device_index]->take_sample(out);
}

std::uint64_t SimulationRuntimeSession::now_ns() const noexcept {
  return des_ ? des_->clock().now_ns() : last_time_ns_;
}

RuntimeSessionStatus SimulationRuntimeSession::close() noexcept {
  if (!opened_) {
    clear_closed_resources();
    return RuntimeSessionStatus::Ok;
  }
  const RuntimeSessionStatus stopped = request_stop();
  if (stopped != RuntimeSessionStatus::Ok)
    return stopped;
  for (const auto &host : hosts_) {
    if (host->pending_samples() != 0U) {
      last_host_status_ = RuntimeHostStatus::Busy;
      return RuntimeSessionStatus::Busy;
    }
  }

  RuntimeSessionStatus result = RuntimeSessionStatus::Ok;
  for (const auto &host : hosts_) {
    const bool was_open = host->is_open();
    const RuntimeHostStatus status = host->close();
    if (status == RuntimeHostStatus::Ok) {
      if (was_open)
        ++counters_.cores_closed;
      continue;
    }
    last_host_status_ = status;
    if (status == RuntimeHostStatus::Busy)
      result = RuntimeSessionStatus::Busy;
    else if (result == RuntimeSessionStatus::Ok)
      result = map_host_status(status);
  }
  if (result != RuntimeSessionStatus::Ok)
    return result;
  const RuntimeSessionStats final_stats = stats();
  if (!metrics_absorbed_) {
    for (const auto &host : hosts_) {
      const RuntimeHostMetrics metrics = host->metrics();
      add_saturating(&counters_.provider_requests, metrics.provider_requests);
      add_saturating(&counters_.provider_responses, metrics.provider_responses);
      add_saturating(&counters_.completions_consumed,
                     metrics.completions_consumed);
      add_saturating(&counters_.external_completions_consumed,
                     metrics.completions_consumed);
      add_saturating(&counters_.internal_completions_consumed,
                     metrics.internal_completions_consumed);
      add_saturating(&counters_.samples_produced, metrics.samples_produced);
      add_saturating(&counters_.core_allocator_current_bytes,
                     metrics.core_allocator_current_bytes);
      add_saturating(&counters_.sum_core_allocator_peak_bytes,
                     metrics.core_allocator_peak_bytes);
    }
    metrics_absorbed_ = true;
  }
  counters_.virtual_energy = final_stats.virtual_energy;
  counters_.sleep = final_stats.sleep;
  if (network_)
    counters_.network = network_->metrics();
  clear_closed_resources();
  opened_ = false;
  stopping_ = false;
  draining_ = false;
  return RuntimeSessionStatus::Ok;
}

RuntimeHostStatus SimulationRuntimeSession::last_host_status() const noexcept {
  return last_host_status_;
}

uim::sim::DispatchStatus SimulationRuntimeSession::dispatch(
    std::uint64_t event_key, void *context) noexcept {
  auto *session = static_cast<SimulationRuntimeSession *>(context);
  if (session == nullptr || !session->hal_)
    return uim::sim::DispatchStatus::Failed;
  session->account_energy_until(session->des_->clock().now_ns());
  /* Session HAL slot indexes are limited to [0, 99], so its
     (slot_index << 32) | generation keys cannot set bit 63. Network events
     reserve that bit as a disjoint type tag. */
  if ((event_key & (UINT64_C(1) << 63U)) != 0U) {
    uim_time_point_v1_t now{};
    now.struct_size = sizeof(now);
    now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    now.time_domain_id = session->config_.time_domain_id;
    now.epoch_id = session->config_.epoch_id;
    now.nanoseconds = session->des_->clock().now_ns();
    if (!session->network_ ||
        session->network_->dispatch(event_key, now) != VirtualNetworkStatus::Ok) {
      session->last_host_status_ = RuntimeHostStatus::HalError;
      return uim::sim::DispatchStatus::Failed;
    }
    const VirtualNetworkStatus pumped = session->pump_network();
    return pumped == VirtualNetworkStatus::Ok ||
                   pumped == VirtualNetworkStatus::Capacity
               ? uim::sim::DispatchStatus::Ok
               : uim::sim::DispatchStatus::Failed;
  }
  if (event_key == kIdentityTickEvent)
    return session->dispatch_identity_tick();
  if ((event_key & kSleepEvent) != 0U)
    return session->dispatch_sleep_wake(event_key);
  std::uint64_t owner = 0U;
  if (session->hal_->consume_wake_event(event_key, &owner) !=
      ClockTimerStatus::Ok) {
    session->last_host_status_ = RuntimeHostStatus::HalError;
    return uim::sim::DispatchStatus::Failed;
  }
  for (std::size_t i = 0U; i < session->hosts_.size(); ++i) {
    const auto &host = session->hosts_[i];
    if (host->owner_key() != owner)
      continue;
    if (session->host_faults_[i] != RuntimeHostStatus::Ok)
      return uim::sim::DispatchStatus::Ok;
    session->charge_compute(i);
    const RuntimeHostStatus status = host->on_wake();
    if (status == RuntimeHostStatus::Ok) {
      session->pending_service_[i] = 0U;
      session->last_host_status_ = RuntimeHostStatus::Ok;
      const VirtualNetworkStatus pumped = session->pump_network();
      return pumped == VirtualNetworkStatus::Ok ||
                     pumped == VirtualNetworkStatus::Capacity
                 ? uim::sim::DispatchStatus::Ok
                 : uim::sim::DispatchStatus::Failed;
    }
    if (status == RuntimeHostStatus::Capacity)
      session->pending_service_[i] = 1U;
    session->host_faults_[i] = status;
    session->last_host_status_ = status;
    if (status == RuntimeHostStatus::HalError)
      return uim::sim::DispatchStatus::Failed;
    return uim::sim::DispatchStatus::Ok;
  }
  session->last_host_status_ = RuntimeHostStatus::InvalidState;
  return uim::sim::DispatchStatus::Failed;
}

uim::sim::DispatchStatus SimulationRuntimeSession::dispatch_sleep_wake(
    std::uint64_t event_key) noexcept {
  if ((event_key & ~(kSleepEvent |
        (kSleepGenerationMask << 32U) | kSleepDeviceMask)) != 0U)
    return uim::sim::DispatchStatus::Failed;
  const std::size_t device_index = static_cast<std::size_t>(
      event_key & kSleepDeviceMask);
  const std::uint64_t generation =
      (event_key >> 32U) & kSleepGenerationMask;
  if ((event_key & kSleepEvent) == 0U || device_index >= sleep_states_.size())
    return uim::sim::DispatchStatus::Failed;
  DeviceSleepState &state = sleep_states_[device_index];
  if (!state.wake_scheduled || state.generation != generation)
    return uim::sim::DispatchStatus::Failed;
  state.wake_scheduled = false;
  state.wake_token = {};
  if (!state.sleeping) return uim::sim::DispatchStatus::Ok;
  if (!network_ || !network_->set_endpoint_online(
          kNetworkAddressBase + device_index, true)) {
    last_host_status_ = RuntimeHostStatus::HalError;
    return uim::sim::DispatchStatus::Failed;
  }
  state.sleeping = false;
  add_saturating(&sleep_metrics_.wakeups, 1U);

  const std::uint64_t now_ns = des_->clock().now_ns();
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = now_ns;
  /* Reauthenticate only this awake endpoint and its current direct peers.
     The simulator uses topology to deliver the wake event, while Core still
     learns neighbors solely from signed identity hellos. */
  if (config_.identity_enabled) {
    const auto wake_identity = [this, &now](std::size_t host_index) noexcept {
      if (host_index >= hosts_.size() || sleep_states_[host_index].sleeping)
        return UIM_OK;
      charge_compute(host_index);
      return hosts_[host_index]->identity_wake(&now);
    };
    uim_status_t identity = wake_identity(device_index);
    if (identity != UIM_OK && identity != UIM_CORE_RUNTIME_ERR_QUEUE_FULL) {
      last_host_status_ = RuntimeHostStatus::CoreError;
      return uim::sim::DispatchStatus::Failed;
    }
    const std::size_t peer_count =
        network_->direct_peer_count(kNetworkAddressBase + device_index);
    for (std::size_t peer = 0U; peer < peer_count; ++peer) {
        std::uint64_t address = 0U;
        if (!network_->direct_peer_at(kNetworkAddressBase + device_index,
                                      peer, &address) ||
            address < kNetworkAddressBase ||
            address - kNetworkAddressBase >= hosts_.size())
          continue;
        identity = wake_identity(static_cast<std::size_t>(
            address - kNetworkAddressBase));
        if (identity != UIM_OK && identity != UIM_CORE_RUNTIME_ERR_QUEUE_FULL) {
          last_host_status_ = RuntimeHostStatus::CoreError;
          return uim::sim::DispatchStatus::Failed;
        }
    }
  }
  const VirtualNetworkStatus pumped = pump_network();
  if (pumped != VirtualNetworkStatus::Ok &&
      pumped != VirtualNetworkStatus::Capacity) {
    last_host_status_ = RuntimeHostStatus::HalError;
    return uim::sim::DispatchStatus::Failed;
  }
  return uim::sim::DispatchStatus::Ok;
}

uim::sim::DispatchStatus SimulationRuntimeSession::dispatch_identity_tick()
    noexcept {
  if (!identity_tick_scheduled_ || !config_.identity_enabled || !des_)
    return uim::sim::DispatchStatus::Failed;
  identity_tick_scheduled_ = false;
  if (stopping_) return uim::sim::DispatchStatus::Ok;
  const std::uint64_t now_ns = des_->clock().now_ns();
  if (draining_) {
    /* Drain in-flight Core work and network frames without starting another
       identity discovery round. Otherwise every drain tick can create fresh
       pending routes and prevent stop from ever reaching a quiescent state. */
    for (const auto &host : hosts_) {
      const RuntimeHostStatus status = host->service();
      if (status != RuntimeHostStatus::Ok &&
          status != RuntimeHostStatus::Busy &&
          status != RuntimeHostStatus::Capacity) {
        last_host_status_ = status;
        return uim::sim::DispatchStatus::Failed;
      }
    }
    const VirtualNetworkStatus pumped = pump_network();
    if (pumped != VirtualNetworkStatus::Ok &&
        pumped != VirtualNetworkStatus::Capacity) {
      last_host_status_ = RuntimeHostStatus::HalError;
      return uim::sim::DispatchStatus::Failed;
    }
    const std::uint64_t next_identity_interval = std::max(
        std::uint64_t{1U},
        std::max(config_.identity_hello_interval_ns,
                 config_.route_pending_timeout_ns));
    if (next_identity_interval >
        std::numeric_limits<std::uint64_t>::max() - now_ns) {
      last_host_status_ = RuntimeHostStatus::InvalidArgument;
      return uim::sim::DispatchStatus::Failed;
    }
    const auto scheduled = des_->scheduler().schedule(
        now_ns + next_identity_interval, 0, kIdentityTickEvent,
        &identity_tick_token_);
    if (scheduled != uim::sim::SchedulerStatus::Ok) {
      last_host_status_ = RuntimeHostStatus::HalError;
      return uim::sim::DispatchStatus::Failed;
    }
    identity_tick_scheduled_ = true;
    return uim::sim::DispatchStatus::Ok;
  }
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = now_ns;
  for (std::size_t i = 0U; i < hosts_.size(); ++i) {
    if (sleep_states_[i].sleeping) continue;
    charge_compute(i);
    const uim_status_t status = hosts_[i]->identity_poll(&now);
    if (status == UIM_CORE_RUNTIME_ERR_QUEUE_FULL) {
      last_host_status_ = RuntimeHostStatus::Capacity;
      continue;
    }
    if (status != UIM_OK) {
      last_host_status_ = status == UIM_CORE_RUNTIME_ERR_QUEUE_FULL
                              ? RuntimeHostStatus::Capacity
                              : RuntimeHostStatus::CoreError;
      return status == UIM_CORE_RUNTIME_ERR_QUEUE_FULL
                 ? uim::sim::DispatchStatus::Ok
                 : uim::sim::DispatchStatus::Failed;
    }
  }
  const VirtualNetworkStatus pumped = pump_network();
  if (pumped != VirtualNetworkStatus::Ok &&
      pumped != VirtualNetworkStatus::Capacity) {
    last_host_status_ = RuntimeHostStatus::HalError;
    return uim::sim::DispatchStatus::Failed;
  }
  const std::uint64_t next_identity_interval = draining_
      ? std::max(config_.identity_hello_interval_ns,
                 config_.route_pending_timeout_ns)
      : config_.identity_hello_interval_ns;
  if (next_identity_interval >
      std::numeric_limits<std::uint64_t>::max() - now_ns) {
    last_host_status_ = RuntimeHostStatus::InvalidArgument;
    return uim::sim::DispatchStatus::Failed;
  }
  const auto scheduled = des_->scheduler().schedule(
      now_ns + next_identity_interval, 0, kIdentityTickEvent,
      &identity_tick_token_);
  if (scheduled != uim::sim::SchedulerStatus::Ok) {
    last_host_status_ = RuntimeHostStatus::HalError;
    return uim::sim::DispatchStatus::Failed;
  }
  identity_tick_scheduled_ = true;
  return uim::sim::DispatchStatus::Ok;
}

RuntimeSessionStatus SimulationRuntimeSession::map_host_status(
    RuntimeHostStatus status) const noexcept {
  switch (status) {
  case RuntimeHostStatus::Ok: return RuntimeSessionStatus::Ok;
  case RuntimeHostStatus::Busy: return RuntimeSessionStatus::Busy;
  case RuntimeHostStatus::InvalidArgument:
    return RuntimeSessionStatus::InvalidArgument;
  case RuntimeHostStatus::Capacity: return RuntimeSessionStatus::Capacity;
  case RuntimeHostStatus::TimeOverflow:
    return RuntimeSessionStatus::InvalidArgument;
  case RuntimeHostStatus::InvalidState:
  case RuntimeHostStatus::CoreError:
  case RuntimeHostStatus::HalError:
  case RuntimeHostStatus::ProviderError:
    return RuntimeSessionStatus::HostError;
  }
  return RuntimeSessionStatus::HostError;
}

VirtualNetworkStatus SimulationRuntimeSession::pump_network() noexcept {
  if (!network_)
    return VirtualNetworkStatus::Ok;
  VirtualNetworkStatus status = VirtualNetworkStatus::Ok;
  for (std::size_t pass = 0U; pass < kServiceIterations; ++pass) {
    status = network_->pump(network_hosts_, des_->clock().now_ns());
    if (status != VirtualNetworkStatus::Ok &&
        status != VirtualNetworkStatus::Capacity) {
      sync_network_energy();
      return status;
    }
    bool serviced_delivery = false;
    for (std::size_t i = 0U; i < hosts_.size(); ++i) {
      if (!hosts_[i]->has_pending_delivery_service()) continue;
      if (host_faults_[i] != RuntimeHostStatus::Ok) continue;
      charge_compute(i);
      const RuntimeHostStatus host_status =
          hosts_[i]->service_pending_delivery();
      if (host_status == RuntimeHostStatus::Ok) {
        serviced_delivery = true;
        pending_service_[i] = 0U;
        last_host_status_ = RuntimeHostStatus::Ok;
        continue;
      }
      host_faults_[i] = host_status;
      pending_service_[i] = host_status == RuntimeHostStatus::Capacity ? 1U : 0U;
      last_host_status_ = host_status;
      if (host_status == RuntimeHostStatus::HalError) {
        sync_network_energy();
        return VirtualNetworkStatus::Internal;
      }
    }
    if (!serviced_delivery) {
      sync_network_energy();
      return status;
    }
  }
  sync_network_energy();
  for (const auto &host : hosts_)
    if (host->has_pending_delivery_service())
      return VirtualNetworkStatus::Capacity;
  return status;
}

bool SimulationRuntimeSession::configure_network_topology() noexcept {
  if (!network_)
    return config_.topology == RuntimeTopologyKind::FullMesh;
  if (config_.topology == RuntimeTopologyKind::FullMesh)
    return true;

  if (!network_->clear_links()) return false;
  const auto connect_pair = [this](std::size_t first,
                                   std::size_t second) noexcept {
    if (first >= config_.device_count || second >= config_.device_count ||
        first == second)
      return false;
    return network_->set_link(kNetworkAddressBase + first,
                              kNetworkAddressBase + second, true) &&
           network_->set_link(kNetworkAddressBase + second,
                              kNetworkAddressBase + first, true);
  };
  const std::size_t count = config_.device_count;
  switch (config_.topology) {
  case RuntimeTopologyKind::FullMesh:
    return true;
  case RuntimeTopologyKind::Chain:
    for (std::size_t i = 1U; i < count; ++i)
      if (!connect_pair(i - 1U, i)) return false;
    return true;
  case RuntimeTopologyKind::Ring:
    if (count < 2U) return true;
    for (std::size_t i = 0U; i < count; ++i)
      if (!connect_pair(i, (i + 1U) % count)) return false;
    return true;
  case RuntimeTopologyKind::Grid: {
    std::size_t columns = config_.grid_columns;
    if (columns == 0U) {
      columns = 1U;
      while (columns < count / columns ||
             (columns == count / columns && count % columns != 0U))
        ++columns;
    }
    for (std::size_t i = 0U; i < count; ++i) {
      const std::size_t column = i % columns;
      if (column + 1U < columns && i + 1U < count &&
          !connect_pair(i, i + 1U))
        return false;
      if (i + columns < count && !connect_pair(i, i + columns))
        return false;
    }
    return true;
  }
  case RuntimeTopologyKind::Star:
    for (std::size_t i = 1U; i < count; ++i)
      if (!connect_pair(0U, i)) return false;
    return true;
  case RuntimeTopologyKind::Explicit:
    for (const auto &[first, second] : config_.topology_links)
      if (!connect_pair(first, second)) return false;
    return true;
  }
  return false;
}

void SimulationRuntimeSession::clear_closed_resources() noexcept {
  identity_tick_scheduled_ = false;
  identity_tick_token_ = {};
  hosts_.clear();
  network_hosts_.clear();
  pending_service_.clear();
  host_faults_.clear();
  sleep_states_.clear();
  energy_states_.clear();
  network_tx_seen_.clear();
  network_rx_seen_.clear();
  providers_.clear();
  network_.reset();
  hal_.reset();
  if (des_)
    last_time_ns_ = des_->clock().now_ns();
  des_.reset();
}

} // namespace uim::platforms::simulation
