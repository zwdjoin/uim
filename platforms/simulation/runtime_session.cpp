#include "runtime_session.hpp"

#include "des_loop.hpp"

#include <limits>
#include <new>
#include <exception>

namespace uim::platforms::simulation {
namespace {
constexpr std::size_t kMaximumDevices = 100U;
constexpr std::size_t kMaximumBufferedSamples = 1000000U;
constexpr std::size_t kMaximumEventsPerRun = 1000100U;
constexpr std::uint64_t kHostEventCapacity = 8U;
constexpr std::uint64_t kMaximumEventPayload = 64U;
constexpr std::uint64_t kSingleTimerAndOperation = 1U;
constexpr std::uint64_t kRequestBytes = 1U;
constexpr std::uint64_t kResultBytes = 4U;
constexpr std::uint64_t kTimerEventsPerPoll = 8U;
constexpr std::size_t kServiceIterations = 8U;
constexpr std::uint32_t kTemperatureOperation = 1U;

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
      config.initial_time_ns >
          std::numeric_limits<std::uint64_t>::max() - config.period_ns ||
      config.device_count >
          std::numeric_limits<std::size_t>::max() / sizeof(void *))
    return RuntimeSessionStatus::InvalidArgument;

  config_ = config;
  counters_ = RuntimeSessionStats{};
  last_time_ns_ = config.initial_time_ns;
  metrics_absorbed_ = false;
  counters_.configured_devices = config.device_count;
  try {
    des_ = std::make_unique<uim::sim::DesLoop>(
        config.initial_time_ns, config.device_count);
    hal_ = std::make_unique<SimulationClockTimerHal>(
        des_->clock(), des_->scheduler(), config.device_count);
    providers_.reserve(config.device_count);
    hosts_.reserve(config.device_count);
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
    const std::uint64_t identity = static_cast<std::uint64_t>(i) + 1U;
    VirtualTemperatureProviderConfig provider_config{};
    provider_config.provider_id = identity;
    provider_config.initial_milli_celsius = config.initial_milli_celsius;
    provider_config.step_milli_celsius = config.step_milli_celsius;
    try {
      providers_.push_back(std::make_unique<VirtualTemperatureProvider>(
          provider_config));
      RuntimeHostConfig host_config{};
      host_config.owner_key = identity;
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
      hosts_.push_back(std::make_unique<SimulationRuntimeHost>(
          *hal_, *providers_.back(), host_config));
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
  return RuntimeSessionStatus::Ok;
}

RuntimeSessionStatus SimulationRuntimeSession::run_until(
    std::uint64_t end_ns) noexcept {
  if (!opened_ || !des_ || !hal_)
    return RuntimeSessionStatus::InvalidState;
  if (end_ns < des_->clock().now_ns())
    return RuntimeSessionStatus::ClockRegression;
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
  if (!opened_)
    return RuntimeSessionStatus::InvalidState;
  stopping_ = true;
  RuntimeSessionStatus result = RuntimeSessionStatus::Ok;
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
      return uim::sim::DispatchStatus::Ok;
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

void SimulationRuntimeSession::clear_closed_resources() noexcept {
  hosts_.clear();
  pending_service_.clear();
  host_faults_.clear();
  providers_.clear();
  hal_.reset();
  if (des_)
    last_time_ns_ = des_->clock().now_ns();
  des_.reset();
}

} // namespace uim::platforms::simulation
