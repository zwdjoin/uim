#include "runtime_session.hpp"

#include "des_loop.hpp"

#include <openssl/crypto.h>
#include <openssl/evp.h>

#include <algorithm>
#include <array>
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
constexpr std::uint64_t kMaximumEventPayload = 64U;
constexpr std::uint64_t kSingleTimerAndOperation = 1U;
constexpr std::uint64_t kRequestBytes = 1U;
constexpr std::uint64_t kResultBytes = 4U;
constexpr std::uint64_t kTimerEventsPerPoll = 8U;
constexpr std::size_t kServiceIterations = 8U;
constexpr std::uint32_t kTemperatureOperation = 1U;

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
} // namespace

SimulationRuntimeSession::SimulationRuntimeSession() noexcept = default;

SimulationRuntimeSession::~SimulationRuntimeSession() noexcept {
  if (opened_ && close() != RuntimeSessionStatus::Ok)
    std::terminate();
}

RuntimeSessionStatus SimulationRuntimeSession::open(
    const RuntimeSessionConfig &config) noexcept {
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
  if (opened_ || des_ || hal_ || !hosts_.empty() || !providers_.empty())
    return RuntimeSessionStatus::InvalidState;
  if (config.device_count == 0U || config.device_count > kMaximumDevices ||
      config.time_domain_id == 0U || config.epoch_id == 0U ||
      config.period_ns == 0U || config.sample_capacity_per_device == 0U ||
      config.sample_capacity_per_device >
          kMaximumBufferedSamples / config.device_count ||
      config.max_events_per_run == 0U ||
      config.max_events_per_run > kMaximumEventsPerRun ||
      config.allocator_budget_bytes == 0U ||
      invalid_identity_config ||
      (!config.remote_capability_grants.empty() &&
       !config.remote_capability_enabled) ||
      (config.remote_capability_enabled &&
       (!config.identity_enabled || !config.network_enabled ||
        config.message_max_payload_bytes <
            UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V1 ||
        config.remote_capability_timeout_ns == 0U)) ||
      (config.network_enabled &&
       (config.network_packet_capacity == 0U ||
        config.network_session_generation == 0U ||
        config.network_packet_capacity >
            std::numeric_limits<std::size_t>::max() - config.device_count ||
        (config.network_duplicate_every_n != 0U &&
         config.network_packet_capacity < 2U) ||
        config.message_queue_capacity_per_core == 0U ||
        config.message_max_payload_bytes == 0U ||
        config.message_max_payload_bytes > UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)) ||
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

  config_ = config;
  counters_ = RuntimeSessionStats{};
  last_time_ns_ = config.initial_time_ns;
  metrics_absorbed_ = false;
  counters_.configured_devices = config.device_count;
  SimulationIdentityCredentials identity_credentials{};
  if (config.identity_enabled &&
      !make_simulation_credentials(&identity_credentials, config.device_count))
    return RuntimeSessionStatus::Capacity;
  try {
    const std::size_t scheduler_capacity = config.device_count +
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
  } catch (...) {
    clear_closed_resources();
    return RuntimeSessionStatus::Capacity;
  }
  opened_ = true;

  const std::uint64_t first_deadline =
      config.initial_time_ns + config.period_ns;
  for (std::size_t i = 0U; i < config.device_count; ++i) {
    const std::uint64_t instance_ordinal = static_cast<std::uint64_t>(i) + 1U;
    VirtualTemperatureProviderConfig provider_config{};
    provider_config.provider_id = instance_ordinal;
    provider_config.initial_milli_celsius = config.initial_milli_celsius;
    provider_config.step_milli_celsius = config.step_milli_celsius;
    try {
      providers_.push_back(std::make_unique<VirtualTemperatureProvider>(
          provider_config));
      RuntimeHostConfig host_config{};
      host_config.owner_key = instance_ordinal;
      host_config.time_domain_id = config.time_domain_id;
      host_config.epoch_id = config.epoch_id;
      host_config.allocator_budget_bytes = config.allocator_budget_bytes;
      host_config.first_deadline_ns = first_deadline;
      host_config.period_ns = config.period_ns;
      host_config.event_capacity = kHostEventCapacity;
      host_config.max_event_payload_bytes = kMaximumEventPayload;
      host_config.timer_capacity = kSingleTimerAndOperation;
      host_config.operation_capacity = kSingleTimerAndOperation;
      host_config.completion_capacity = kSingleTimerAndOperation;
      host_config.max_request_bytes = kRequestBytes;
      host_config.max_result_bytes = kResultBytes;
      host_config.max_timer_events_per_poll = kTimerEventsPerPoll;
      host_config.sample_capacity = config.sample_capacity_per_device;
      host_config.service_iteration_limit = kServiceIterations;
      host_config.operation_kind = kTemperatureOperation;
      host_config.messaging_enabled = config.network_enabled;
      /* Network locator uses a disjoint numeric namespace from local IDs. */
      host_config.network_address = kNetworkAddressBase + i;
      host_config.network_session_generation =
          config.network_session_generation;
      host_config.message_outbound_capacity =
          config.message_queue_capacity_per_core;
      host_config.message_inbound_capacity =
          config.message_queue_capacity_per_core;
      host_config.message_max_payload_bytes =
          config.message_max_payload_bytes;
      host_config.identity_enabled = config.identity_enabled;
      host_config.remote_capability_enabled =
          config.remote_capability_enabled;
      host_config.remote_capability_timeout_ns =
          config.remote_capability_timeout_ns;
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
    for (const auto &host : hosts_) {
      const uim_status_t status = host->identity_poll(&now);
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
    std::uint64_t end_ns) noexcept {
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
      this);
  add_saturating(&counters_.events_dispatched,
                 static_cast<std::uint64_t>(result.events_dispatched));
  last_time_ns_ = des_->clock().now_ns();
  switch (result.status) {
  case uim::sim::DesStatus::Ok:
    for (const RuntimeHostStatus fault : host_faults_) {
      if (fault != RuntimeHostStatus::Ok)
        return map_host_status(fault);
    }
    return RuntimeSessionStatus::Ok;
  case uim::sim::DesStatus::ClockRegression:
    return RuntimeSessionStatus::ClockRegression;
  case uim::sim::DesStatus::BudgetExhausted:
    return RuntimeSessionStatus::EventBudgetExhausted;
  case uim::sim::DesStatus::DispatchFailed:
    return map_host_status(last_host_status_);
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
  if (network_ && !network_->empty()) return RuntimeSessionStatus::Busy;
  stopping_ = true;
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

RuntimeSessionStats SimulationRuntimeSession::stats() const noexcept {
  RuntimeSessionStats result = counters_;
  if (network_)
    result.network = network_->metrics();
  if (metrics_absorbed_)
    return result;
  for (const auto &host : hosts_) {
    const RuntimeHostMetrics metrics = host->metrics();
    add_saturating(&result.provider_requests, metrics.provider_requests);
    add_saturating(&result.provider_responses, metrics.provider_responses);
    add_saturating(&result.completions_consumed,
                   metrics.completions_consumed);
    add_saturating(&result.samples_produced, metrics.samples_produced);
    add_saturating(&result.core_allocator_current_bytes,
                   metrics.core_allocator_current_bytes);
    add_saturating(&result.sum_core_allocator_peak_bytes,
                   metrics.core_allocator_peak_bytes);
  }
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
  const std::uint64_t now = des_->clock().now_ns();
  if (config_.identity_enabled) {
    uim_time_point_v1_t point{};
    point.struct_size = sizeof(point);
    point.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    point.time_domain_id = config_.time_domain_id;
    point.epoch_id = config_.epoch_id;
    point.nanoseconds = now;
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
  const uim_status_t status = hosts_[source_device]->send_message(
      kNetworkAddressBase + destination_device, message_type,
      payload, payload_size, &id);
  if (status == UIM_OK)
    return RuntimeSessionStatus::Ok;
  if (status == UIM_CORE_RUNTIME_ERR_QUEUE_FULL)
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

uim_status_t SimulationRuntimeSession::remote_capability_query(
    std::size_t caller_device, std::size_t provider_device,
    std::uint32_t cursor, std::uint64_t *out_request_id) noexcept {
  if (!opened_ || !config_.remote_capability_enabled || !network_ ||
      caller_device >= hosts_.size() || provider_device >= hosts_.size() ||
      caller_device == provider_device || out_request_id == nullptr)
    return UIM_ERR_INVALID_ARGUMENT;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  const uim_status_t poll = hosts_[caller_device]->identity_poll(&now);
  if (poll != UIM_OK) return poll;
  std::uint64_t count = 0U;
  const uim_status_t count_status =
      hosts_[caller_device]->identity_neighbor_count(&now, &count);
  if (count_status != UIM_OK) return count_status;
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
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  const uim_status_t poll = hosts_[caller_device]->identity_poll(&now);
  if (poll != UIM_OK) return poll;
  const uim_status_t queued = hosts_[caller_device]->remote_capability_invoke(
      reference, operation_kind, &now, out_request_id);
  if (queued != UIM_OK) return queued;
  const RuntimeHostStatus serviced = hosts_[caller_device]->service();
  return serviced == RuntimeHostStatus::Ok ? UIM_OK : UIM_ERR_INTERNAL;
}

uim_status_t SimulationRuntimeSession::remote_capability_retry(
    std::size_t caller_device, std::uint64_t request_id) noexcept {
  if (!opened_ || !config_.remote_capability_enabled || caller_device >= hosts_.size())
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = des_->clock().now_ns();
  const uim_status_t queued =
      hosts_[caller_device]->remote_capability_retry(request_id, &now);
  if (queued != UIM_OK) return queued;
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
  if (!opened_ || !network_ || source_device >= hosts_.size() ||
      destination_device >= hosts_.size())
    return false;
  return network_->set_link(kNetworkAddressBase + source_device,
                            kNetworkAddressBase + destination_device,
                            connected);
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
  if (!metrics_absorbed_) {
    for (const auto &host : hosts_) {
      const RuntimeHostMetrics metrics = host->metrics();
      add_saturating(&counters_.provider_requests, metrics.provider_requests);
      add_saturating(&counters_.provider_responses, metrics.provider_responses);
      add_saturating(&counters_.completions_consumed,
                     metrics.completions_consumed);
      add_saturating(&counters_.samples_produced, metrics.samples_produced);
      add_saturating(&counters_.core_allocator_current_bytes,
                     metrics.core_allocator_current_bytes);
      add_saturating(&counters_.sum_core_allocator_peak_bytes,
                     metrics.core_allocator_peak_bytes);
    }
    metrics_absorbed_ = true;
  }
  if (network_)
    counters_.network = network_->metrics();
  clear_closed_resources();
  opened_ = false;
  stopping_ = false;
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

uim::sim::DispatchStatus SimulationRuntimeSession::dispatch_identity_tick()
    noexcept {
  if (!identity_tick_scheduled_ || !config_.identity_enabled || !des_)
    return uim::sim::DispatchStatus::Failed;
  identity_tick_scheduled_ = false;
  if (stopping_) return uim::sim::DispatchStatus::Ok;
  const std::uint64_t now_ns = des_->clock().now_ns();
  uim_time_point_v1_t now{};
  now.struct_size = sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = config_.time_domain_id;
  now.epoch_id = config_.epoch_id;
  now.nanoseconds = now_ns;
  for (const auto &host : hosts_) {
    const uim_status_t status = host->identity_poll(&now);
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
  if (config_.identity_hello_interval_ns >
      std::numeric_limits<std::uint64_t>::max() - now_ns) {
    last_host_status_ = RuntimeHostStatus::InvalidArgument;
    return uim::sim::DispatchStatus::Failed;
  }
  const auto scheduled = des_->scheduler().schedule(
      now_ns + config_.identity_hello_interval_ns, 0, kIdentityTickEvent,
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
  return network_->pump(network_hosts_, des_->clock().now_ns());
}

void SimulationRuntimeSession::clear_closed_resources() noexcept {
  identity_tick_scheduled_ = false;
  identity_tick_token_ = {};
  hosts_.clear();
  network_hosts_.clear();
  pending_service_.clear();
  host_faults_.clear();
  providers_.clear();
  network_.reset();
  hal_.reset();
  if (des_)
    last_time_ns_ = des_->clock().now_ns();
  des_.reset();
}

} // namespace uim::platforms::simulation
