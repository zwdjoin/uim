#include "runtime_host.hpp"

#include <openssl/crypto.h>

#include <algorithm>
#include <exception>
#include <limits>
#include <new>

namespace uim::platforms::simulation {

struct SimulationRuntimeHost::AllocatorContext {
  std::uint64_t budget;
  std::uint64_t current_bytes = 0;
  std::uint64_t peak_bytes = 0;
};

namespace {
bool valid_environment_pair(std::uint32_t capability,
                            std::uint32_t operation) noexcept {
  return (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1 &&
          operation == UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1) ||
         (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1 &&
          operation == UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_PERCENT_V1) ||
         (capability == UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1 &&
          operation == UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_PASCAL_V1);
}

bool same_operation(const uim_operation_id_v1_t &a,
                    const uim_operation_id_v1_t &b) noexcept {
  return a.opaque[0] == b.opaque[0] && a.opaque[1] == b.opaque[1];
}

void increment(std::uint64_t *value) noexcept {
  if (*value != std::numeric_limits<std::uint64_t>::max())
    ++*value;
}

std::int32_t decode_i32_le(const unsigned char *bytes) noexcept {
  const std::uint32_t raw = static_cast<std::uint32_t>(bytes[0]) |
                            (static_cast<std::uint32_t>(bytes[1]) << 8U) |
                            (static_cast<std::uint32_t>(bytes[2]) << 16U) |
                            (static_cast<std::uint32_t>(bytes[3]) << 24U);
  if (raw <=
      static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
    return static_cast<std::int32_t>(raw);
  const std::uint32_t magnitude =
      std::numeric_limits<std::uint32_t>::max() - raw;
  return static_cast<std::int32_t>(-1 - static_cast<std::int64_t>(magnitude));
}
} // namespace

SimulationRuntimeHost::SimulationRuntimeHost(
    SimulationClockTimerHal &hal, VirtualTemperatureProvider &provider,
    RuntimeHostConfig config) noexcept
    : hal_(hal), provider_(provider), endpoint_(provider), config_(config) {}

SimulationRuntimeHost::~SimulationRuntimeHost() noexcept {
  if (core_ != nullptr && close() != RuntimeHostStatus::Ok)
    std::terminate();
}

void *SimulationRuntimeHost::allocate_core(void *context, std::size_t size,
                                           std::size_t alignment) {
  auto *allocator = static_cast<AllocatorContext *>(context);
  const std::uint64_t requested = static_cast<std::uint64_t>(size);
  if (allocator == nullptr || requested > allocator->budget -
                                             (allocator->current_bytes > allocator->budget
                                                  ? allocator->budget
                                                  : allocator->current_bytes))
    return nullptr;
  if (alignment < __STDCPP_DEFAULT_NEW_ALIGNMENT__)
    alignment = __STDCPP_DEFAULT_NEW_ALIGNMENT__;
  void *pointer = ::operator new(size, std::align_val_t(alignment),
                                 std::nothrow);
  if (pointer != nullptr) {
    allocator->current_bytes += requested;
    if (allocator->current_bytes > allocator->peak_bytes)
      allocator->peak_bytes = allocator->current_bytes;
  }
  return pointer;
}

void SimulationRuntimeHost::deallocate_core(void *context, void *pointer,
                                            std::size_t size,
                                            std::size_t alignment) {
  if (pointer == nullptr)
    return;
  auto *allocator = static_cast<AllocatorContext *>(context);
  if (allocator != nullptr) {
    const std::uint64_t released = static_cast<std::uint64_t>(size);
    allocator->current_bytes = released <= allocator->current_bytes
                                   ? allocator->current_bytes - released
                                   : 0U;
  }
  if (alignment < __STDCPP_DEFAULT_NEW_ALIGNMENT__)
    alignment = __STDCPP_DEFAULT_NEW_ALIGNMENT__;
  ::operator delete(pointer, std::align_val_t(alignment));
}

RuntimeHostStatus SimulationRuntimeHost::open() noexcept {
  if (opened_)
    return RuntimeHostStatus::InvalidState;
  if (config_.owner_key == 0U || config_.time_domain_id == 0U ||
      config_.epoch_id == 0U || provider_.provider_id() == 0U ||
      config_.allocator_budget_bytes == 0U || config_.period_ns == 0U ||
      config_.event_capacity == 0U || config_.timer_capacity == 0U ||
      config_.operation_capacity == 0U || config_.completion_capacity == 0U ||
      config_.max_request_bytes < 1U || config_.max_result_bytes < 4U ||
      config_.max_event_payload_bytes < 64U ||
      config_.max_timer_events_per_poll == 0U ||
      config_.sample_capacity == 0U || config_.service_iteration_limit == 0U ||
      (config_.remote_capability_enabled &&
       config_.temperature_provider_enabled &&
       (!valid_environment_pair(config_.capability_kind,
                                config_.operation_kind) ||
        config_.provider_request_code == 0U)) ||
      (config_.messaging_enabled &&
       (config_.network_address == 0U ||
        config_.network_session_generation == 0U ||
        config_.message_outbound_capacity == 0U ||
        config_.message_inbound_capacity == 0U ||
        config_.message_max_payload_bytes == 0U ||
        config_.message_max_payload_bytes >
            UIM_CORE_MESSAGE_MAX_PAYLOAD_V1)) ||
      (config_.identity_enabled &&
       (!config_.messaging_enabled || config_.identity_hello_interval_ns == 0U ||
        config_.identity_neighbor_lease_ns <
            config_.identity_hello_interval_ns ||
        config_.identity_max_neighbors > config_.trusted_devices.size() ||
        config_.message_max_payload_bytes <
            UIM_CORE_IDENTITY_AUTHENTICATED_OVERHEAD_V1 ||
        config_.trusted_devices.size() >
            UIM_CORE_IDENTITY_MAX_TRUSTED_DEVICES_V1)) ||
      (config_.routing_enabled &&
       (!config_.identity_enabled || !config_.messaging_enabled ||
        config_.message_max_payload_bytes < UINT64_C(772) ||
        config_.route_capacity == 0U ||
        config_.route_discovery_capacity == 0U ||
        config_.route_pending_capacity == 0U ||
        config_.route_duplicate_capacity == 0U ||
        config_.route_max_hops == 0U || config_.route_max_hops > 255U ||
        config_.route_lease_ns == 0U ||
        config_.route_pending_timeout_ns == 0U)) ||
      (config_.remote_capability_enabled &&
       (!config_.identity_enabled || !config_.messaging_enabled ||
        config_.remote_capability_allowed_peers.size() >
            UIM_CORE_REMOTE_CAPABILITY_MAX_ALLOWED_PEERS_V1 ||
        config_.remote_capability_timeout_ns == 0U ||
        config_.message_max_payload_bytes <
            UIM_CORE_REMOTE_CAPABILITY_REQUIRED_MESSAGE_PAYLOAD_V2)) ||
      (config_.resource_management_enabled &&
       (!config_.identity_enabled || !config_.messaging_enabled ||
        config_.resource_allowed_peers.size() >
            UIM_CORE_RESOURCE_MAX_ALLOWED_PEERS_V1 ||
        config_.resource_max_in_flight == 0U ||
        config_.resource_response_capacity < config_.resource_max_in_flight ||
        config_.resource_cache_capacity == 0U ||
        config_.resource_cache_ttl_ns == 0U ||
        config_.resource_request_timeout_ns == 0U ||
        config_.message_max_payload_bytes <
            UIM_CORE_RESOURCE_REQUIRED_MESSAGE_PAYLOAD_V1)) ||
      (config_.task_management_enabled &&
       (!config_.remote_capability_enabled ||
        !config_.resource_management_enabled || config_.task_capacity == 0U ||
        config_.task_max_description_bytes == 0U ||
        config_.task_max_description_bytes > config_.max_request_bytes)) ||
      config_.max_request_bytes > static_cast<std::uint64_t>(SIZE_MAX) ||
      config_.max_result_bytes > static_cast<std::uint64_t>(SIZE_MAX) ||
      config_.sample_capacity > SIZE_MAX / sizeof(TemperatureSample)) {
    return RuntimeHostStatus::InvalidArgument;
  }
  try {
    request_buffer_.resize(static_cast<std::size_t>(config_.max_request_bytes));
    result_buffer_.resize(static_cast<std::size_t>(config_.max_result_bytes));
    samples_.resize(config_.sample_capacity);
    allocator_context_ = std::make_unique<AllocatorContext>();
  } catch (...) {
    return RuntimeHostStatus::Capacity;
  }
  if (!routes_.configure(1U) ||
      (config_.temperature_provider_enabled &&
       !routes_.add(provider_.provider_id(), config_.operation_kind, &endpoint_)))
    return RuntimeHostStatus::Capacity;
  allocator_context_->budget = config_.allocator_budget_bytes;

  uim_core_config_v1_t core_config{};
  core_config.struct_size = sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  uim_allocator_v1_t allocator{};
  allocator.struct_size = sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = allocator_context_.get();
  allocator.allocate = &SimulationRuntimeHost::allocate_core;
  allocator.deallocate = &SimulationRuntimeHost::deallocate_core;
  allocator.instance_budget_bytes = config_.allocator_budget_bytes;
  uim_status_t status = uim_core_create(&core_config, &allocator, &core_);
  if (status != UIM_OK) {
    last_core_status_ = status;
    allocator_context_.reset();
    (void)routes_.remove(provider_.provider_id());
    return map_core_status(status);
  }
  status = uim_core_init(core_);
  if (status != UIM_OK) {
    last_core_status_ = status;
    (void)uim_core_destroy(&core_);
    allocator_context_.reset();
    (void)routes_.remove(provider_.provider_id());
    return map_core_status(status);
  }

  uim_core_runtime_config_v1_t runtime_config{};
  runtime_config.struct_size = sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = config_.event_capacity;
  runtime_config.max_event_payload_bytes = config_.max_event_payload_bytes;
  runtime_config.timer_capacity = config_.timer_capacity;
  runtime_config.operation_capacity = config_.operation_capacity;
  runtime_config.completion_capacity = config_.completion_capacity;
  runtime_config.max_request_bytes = config_.max_request_bytes;
  runtime_config.max_result_bytes = config_.max_result_bytes;
  runtime_config.time_domain_id = config_.time_domain_id;
  runtime_config.epoch_id = config_.epoch_id;
  status = uim_core_runtime_open(core_, &runtime_config, &runtime_);
  if (status != UIM_OK) {
    last_core_status_ = status;
    if (runtime_ == nullptr) {
      (void)uim_core_destroy(&core_);
      allocator_context_.reset();
    }
    if (runtime_ == nullptr) (void)routes_.remove(provider_.provider_id());
    return map_core_status(status);
  }
  if (config_.messaging_enabled) {
    uim_core_messaging_config_v1_t messaging_config{};
    messaging_config.struct_size = sizeof(messaging_config);
    messaging_config.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
    messaging_config.local_address = config_.network_address;
    messaging_config.session_generation =
        config_.network_session_generation;
    messaging_config.outbound_capacity = config_.message_outbound_capacity;
    messaging_config.inbound_capacity = config_.message_inbound_capacity;
    messaging_config.max_payload_bytes = config_.message_max_payload_bytes;
    status = uim_core_runtime_messaging_configure(runtime_, &messaging_config);
    if (status != UIM_OK) {
      last_core_status_ = status;
      if (uim_core_runtime_quiesce(runtime_) == UIM_OK &&
          uim_core_runtime_close(&runtime_) == UIM_OK) {
        (void)uim_core_destroy(&core_);
        allocator_context_.reset();
        (void)routes_.remove(provider_.provider_id());
      }
      return map_core_status(status);
    }
    if (config_.identity_enabled) {
      uim_core_identity_config_v1_t identity_config{};
      identity_config.struct_size = sizeof(identity_config);
      identity_config.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
      std::copy(config_.device_id.begin(), config_.device_id.end(),
                identity_config.local_device_id);
      std::copy(config_.private_seed.begin(), config_.private_seed.end(),
                identity_config.local_private_seed);
      identity_config.max_neighbors = config_.identity_max_neighbors;
      identity_config.hello_interval_ns = config_.identity_hello_interval_ns;
      identity_config.neighbor_lease_ns = config_.identity_neighbor_lease_ns;
      status = uim_core_runtime_identity_configure(
          runtime_, &identity_config, config_.trusted_devices.data(),
          config_.trusted_devices.size());
      OPENSSL_cleanse(identity_config.local_private_seed,
                      sizeof(identity_config.local_private_seed));
      if (status != UIM_OK) {
        OPENSSL_cleanse(config_.private_seed.data(),
                        config_.private_seed.size());
        last_core_status_ = status;
        if (uim_core_runtime_quiesce(runtime_) == UIM_OK &&
            uim_core_runtime_close(&runtime_) == UIM_OK) {
          (void)uim_core_destroy(&core_);
          allocator_context_.reset();
          (void)routes_.remove(provider_.provider_id());
        }
        return map_core_status(status);
      }
      OPENSSL_cleanse(config_.private_seed.data(), config_.private_seed.size());
    }
    if (config_.routing_enabled) {
      uim_core_routing_config_v1_t routing{};
      routing.struct_size = sizeof(routing);
      routing.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
      routing.route_capacity = config_.route_capacity;
      routing.discovery_capacity = config_.route_discovery_capacity;
      routing.pending_capacity = config_.route_pending_capacity;
      routing.duplicate_capacity = config_.route_duplicate_capacity;
      routing.max_hops = config_.route_max_hops;
      routing.route_lease_ns = config_.route_lease_ns;
      routing.pending_timeout_ns = config_.route_pending_timeout_ns;
      status = uim_core_runtime_routing_configure(runtime_, &routing);
      if (status != UIM_OK) {
        last_core_status_ = status;
        if (uim_core_runtime_quiesce(runtime_) == UIM_OK &&
            uim_core_runtime_close(&runtime_) == UIM_OK) {
          (void)uim_core_destroy(&core_);
          allocator_context_.reset();
          (void)routes_.remove(provider_.provider_id());
        }
        return map_core_status(status);
      }
    }
  }
  uim_provider_registry_config_v1_t registry_config{};
  registry_config.struct_size = sizeof(registry_config);
  registry_config.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  registry_config.capacity = 1U;
  status = uim_core_runtime_provider_registry_configure(runtime_,
                                                         &registry_config);
  const bool registry_configured = status == UIM_OK;
  if (status == UIM_OK) {
    uim_provider_descriptor_v1_t descriptor{};
    descriptor.struct_size = sizeof(descriptor);
    descriptor.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
    if (config_.temperature_provider_enabled) {
      descriptor.logical_provider_id = provider_.provider_id();
      descriptor.operation_kind_count = 1U;
      descriptor.operation_kinds[0] = config_.operation_kind;
      status = uim_core_runtime_provider_register(runtime_, &descriptor);
      if (status == UIM_OK) provider_registered_ = true;
    }
  }
  if (status == UIM_OK && (config_.remote_capability_enabled ||
                           config_.resource_management_enabled)) {
    uim_capability_registry_config_v1_t capability_registry{};
    capability_registry.struct_size = sizeof(capability_registry);
    capability_registry.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
    capability_registry.capacity = 1U;
    status = uim_core_capability_registry_configure(runtime_,
                                                    &capability_registry);
    if (status == UIM_OK && config_.remote_capability_enabled &&
        config_.temperature_provider_enabled) {
      uim_capability_descriptor_v1_t capability{};
      capability.struct_size = sizeof(capability);
      capability.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
      capability.capability_kind = config_.capability_kind;
      capability.logical_provider_id = provider_.provider_id();
      capability.operation_kind_count = 1U;
      capability.operation_kinds[0] = config_.operation_kind;
      status = uim_core_capability_create(runtime_, &capability,
                                          &temperature_capability_id_);
      if (status == UIM_OK) capability_registered_ = true;
    }
    if (status == UIM_OK && config_.remote_capability_enabled) {
      uim_core_remote_capability_config_v1_t remote{};
      remote.struct_size = sizeof(remote);
      remote.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
      remote.max_in_flight = 4U;
      remote.response_capacity = 8U;
      remote.dedupe_capacity = 16U;
      remote.reference_capacity = 16U;
      remote.dedupe_ttl_ns = config_.remote_capability_timeout_ns;
      status = uim_core_runtime_remote_capability_configure(runtime_, &remote,
          config_.remote_capability_allowed_peers.data(),
          config_.remote_capability_allowed_peers.size());
    }
  }
  if (status == UIM_OK && config_.resource_management_enabled) {
    uim_core_resource_config_v1_t resource{};
    resource.struct_size = sizeof(resource);
    resource.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
    resource.max_in_flight = config_.resource_max_in_flight;
    resource.response_capacity = config_.resource_response_capacity;
    resource.cache_capacity = config_.resource_cache_capacity;
    resource.cache_ttl_ns = config_.resource_cache_ttl_ns;
    resource.request_timeout_ns = config_.resource_request_timeout_ns;
    status = uim_core_runtime_resource_configure(runtime_, &resource,
        config_.resource_allowed_peers.data(),
        config_.resource_allowed_peers.size());
  }
  if (status == UIM_OK && config_.task_management_enabled) {
    uim_task_manager_config_v1_t tasks{};
    tasks.struct_size = sizeof(tasks);
    tasks.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
    tasks.capacity = config_.task_capacity;
    tasks.max_description_bytes = config_.task_max_description_bytes;
    status = uim_core_runtime_task_manager_configure(runtime_, &tasks);
  }
  if (status != UIM_OK) {
    last_core_status_ = status;
    if (registry_configured) {
      const uim_status_t started = uim_core_start(core_);
      if (started == UIM_OK) {
        (void)uim_core_runtime_quiesce(runtime_);
        if (uim_core_request_stop(core_) == UIM_OK) {
          if (capability_registered_) {
            if (uim_core_capability_release(runtime_,
                    &temperature_capability_id_) == UIM_OK) {
              capability_registered_ = false;
              temperature_capability_id_ = {};
            }
          }
          if (provider_registered_ && !capability_registered_ &&
              uim_core_runtime_provider_unregister(runtime_,
                  provider_.provider_id()) == UIM_OK)
            provider_registered_ = false;
          if (!provider_registered_)
            (void)uim_core_runtime_provider_registry_close(runtime_);
        }
      }
    } else {
      (void)uim_core_runtime_quiesce(runtime_);
    }
    if (runtime_ != nullptr && uim_core_runtime_close(&runtime_) == UIM_OK) {
      (void)uim_core_destroy(&core_);
      allocator_context_.reset();
      (void)routes_.remove(provider_.provider_id());
    }
    return map_core_status(status);
  }
  opened_ = true;
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus SimulationRuntimeHost::start() noexcept {
  if (!opened_ || runtime_ == nullptr || started_)
    return RuntimeHostStatus::InvalidState;
  uim_status_t status = uim_core_start(core_);
  if (status != UIM_OK) {
    last_core_status_ = status;
    return map_core_status(status);
  }
  started_ = true;
  uim_core_poll_result_v1_t poll{};
  RuntimeHostStatus host_status = poll_core(hal_.now_ns(), &poll);
  if (host_status != RuntimeHostStatus::Ok)
    return host_status;

  if (config_.temperature_provider_enabled &&
      config_.periodic_sampling_enabled) {
    uim_periodic_source_config_v1_t source_config{};
    source_config.struct_size = sizeof(source_config);
    source_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.provider_id = provider_.provider_id();
    source_config.operation_kind = config_.operation_kind;
    source_config.period_ns = config_.period_ns;
    source_config.first_deadline =
        time_point(hal_.now_ns(), config_.time_domain_id, config_.epoch_id);
    source_config.first_deadline.nanoseconds = config_.first_deadline_ns;
    source_config.template_size = 1U;
    source_config.template_bytes = &config_.provider_request_code;
    status = uim_core_runtime_periodic_source_start(runtime_, &source_config,
                                                    &source_id_);
    if (status != UIM_OK) {
      last_core_status_ = status;
      return map_core_status(status);
    }
    source_active_ = true;
  }
  return service();
}

RuntimeHostStatus SimulationRuntimeHost::service() noexcept {
  if (!opened_ || runtime_ == nullptr)
    return RuntimeHostStatus::InvalidState;
  return service_at(hal_.now_ns());
}

RuntimeHostStatus SimulationRuntimeHost::on_wake() noexcept {
  return service();
}

RuntimeHostStatus
SimulationRuntimeHost::poll_core(std::uint64_t now_ns,
                                 uim_core_poll_result_v1_t *out) noexcept {
  if (runtime_ == nullptr || out == nullptr)
    return RuntimeHostStatus::InvalidState;
  uim_core_poll_result_v1_t result{};
  result.struct_size = sizeof(result);
  result.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  result.next_wake.struct_size = sizeof(result.next_wake);
  result.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  const uim_time_point_v1_t now =
      time_point(now_ns, config_.time_domain_id, config_.epoch_id);
  const uim_status_t status = uim_core_runtime_poll(
      runtime_, &now, config_.max_timer_events_per_poll, &result);
  last_core_status_ = status;
  if (status != UIM_OK && status != UIM_CORE_RUNTIME_ERR_QUEUE_FULL)
    return map_core_status(status);
  core_wake_valid_ = (result.flags & UIM_CORE_POLL_NEXT_WAKE_VALID) != 0U;
  core_wake_ns_ = core_wake_valid_ ? result.next_wake.nanoseconds : 0U;
  *out = result;
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus
SimulationRuntimeHost::service_at(std::uint64_t now_ns) noexcept {
  if (!opened_ || runtime_ == nullptr || !started_)
    return RuntimeHostStatus::InvalidState;
  bool immediate_pending = false;
  for (std::size_t iteration = 0U; iteration < config_.service_iteration_limit;
       ++iteration) {
    uim_core_poll_result_v1_t poll{};
    RuntimeHostStatus status = poll_core(now_ns, &poll);
    if (status != RuntimeHostStatus::Ok)
      return status;
    immediate_pending =
        (poll.flags & UIM_CORE_POLL_IMMEDIATE_WORK) != 0U;
    bool progress = false;
    status = deliver_pending_response(now_ns, &progress);
    if (status != RuntimeHostStatus::Ok)
      return status;
    if (!quiescing_) {
      status = drain_requests(now_ns, &progress);
      if (status != RuntimeHostStatus::Ok)
        return status;
    }
    status = drain_cancellations(now_ns, &progress);
    if (status != RuntimeHostStatus::Ok)
      return status;
    /* A Remote Capability Operation owns its completion until its signed
       result is queued. Give the Core-owned remote manager a poll after the
       Host submits Provider responses and before the generic Host consumer. */
    if (progress) {
      status = poll_core(now_ns, &poll);
      if (status != RuntimeHostStatus::Ok)
        return status;
      immediate_pending =
          (poll.flags & UIM_CORE_POLL_IMMEDIATE_WORK) != 0U;
    }
    status = drain_completions(now_ns, &progress);
    if (status != RuntimeHostStatus::Ok)
      return status;
    status = release_terminal_source();
    if (status != RuntimeHostStatus::Ok)
      return status;
    if (!progress && (poll.flags & UIM_CORE_POLL_IMMEDIATE_WORK) == 0U)
      break;
  }
  /* If the bounded inline service quantum ended with runnable Core work,
     yield through the DES at the current virtual instant. The scheduler
     assigns a later delta cycle, so this is an event continuation rather
     than a wall-clock or fixed-period polling loop. */
  if (immediate_pending) {
    core_wake_valid_ = true;
    core_wake_ns_ = now_ns;
  }
  return arm_next_wake();
}

RuntimeHostStatus
SimulationRuntimeHost::drain_requests(std::uint64_t now_ns,
                                      bool *out_progress) noexcept {
  if (out_progress == nullptr)
    return RuntimeHostStatus::InvalidArgument;
  for (std::uint64_t i = 0U; i < config_.operation_capacity; ++i) {
    uim_provider_request_v1_t request{};
    request.struct_size = sizeof(request);
    request.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    std::uint64_t required = 0U;
    const uim_status_t status = uim_core_runtime_provider_request_next(
        runtime_, &request, request_buffer_.data(), request_buffer_.size(),
        &required);
    if (status == UIM_CORE_RUNTIME_ERR_EMPTY)
      break;
    if (status != UIM_OK) {
      last_core_status_ = status;
      return map_core_status(status);
    }
    increment(&metrics_.provider_requests);
    ProviderResponsePlan plan{};
    ProviderEndpoint *endpoint = routes_.resolve(request.provider_id,
                                                  request.operation_kind);
    const bool planned = endpoint != nullptr && endpoint->plan_response(
        request.provider_id, request.operation_kind, request.sequence,
        request_buffer_.data(), static_cast<std::size_t>(request.request_size),
        &plan);
    if (!planned) {
      plan.outcome = UIM_PROVIDER_OUTCOME_FAILURE;
      plan.result_code = 0x50524f56U;
      plan.result_size = 0U;
      plan.delay_ns = 0U;
    }
    if (plan.silent) {
      const uim_status_t unknown = uim_core_runtime_operation_mark_unknown(
          runtime_, &request.operation_id, UIM_OPERATION_UNKNOWN_REASON_HOST);
      if (unknown != UIM_OK) {
        last_core_status_ = unknown;
        return map_core_status(unknown);
      }
      *out_progress = true;
      continue;
    }
    if (plan.delay_ns != 0U) {
      RuntimeHostStatus scheduled = schedule_response(
          request.operation_id, request.sequence, plan, now_ns);
      if (scheduled == RuntimeHostStatus::TimeOverflow) {
        const uim_status_t unknown = uim_core_runtime_operation_mark_unknown(
            runtime_, &request.operation_id, UIM_OPERATION_UNKNOWN_REASON_HOST);
        if (unknown != UIM_OK)
          return map_core_status(unknown);
      } else if (scheduled != RuntimeHostStatus::Ok) {
        return scheduled;
      }
      *out_progress = true;
      break;
    }
    const uim_status_t response = uim_core_runtime_provider_respond(
        runtime_, &request.operation_id, plan.outcome, plan.result_code,
        plan.result_size == 0U ? nullptr : plan.result.data(),
        plan.result_size);
    if (response != UIM_OK) {
      last_core_status_ = response;
      return map_core_status(response);
    }
    increment(&metrics_.provider_responses);
    if (plan.duplicate) {
      last_duplicate_response_status_ = uim_core_runtime_provider_respond(
          runtime_, &request.operation_id, plan.outcome, plan.result_code,
          plan.result_size == 0U ? nullptr : plan.result.data(),
          plan.result_size);
    }
    *out_progress = true;
  }
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus
SimulationRuntimeHost::drain_cancellations(std::uint64_t now_ns,
                                           bool *out_progress) noexcept {
  if (out_progress == nullptr)
    return RuntimeHostStatus::InvalidArgument;
  uim_provider_cancel_v1_t cancel{};
  cancel.struct_size = sizeof(cancel);
  cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  const uim_status_t status =
      uim_core_runtime_provider_cancel_next(runtime_, &cancel);
  if (status == UIM_CORE_RUNTIME_ERR_EMPTY)
    return RuntimeHostStatus::Ok;
  if (status != UIM_OK) {
    last_core_status_ = status;
    return map_core_status(status);
  }
  const bool already_unknown =
      pending_response_.active &&
      same_operation(pending_response_.operation_id, cancel.operation_id) &&
      pending_response_.plan.outcome == UIM_PROVIDER_OUTCOME_CANCELLED;
  if (already_unknown)
    return RuntimeHostStatus::Ok;
  if (pending_response_.active &&
      same_operation(pending_response_.operation_id, cancel.operation_id)) {
    const ClockTimerStatus disarmed = hal_.disarm_wake(config_.owner_key);
    if (disarmed != ClockTimerStatus::Ok)
      return RuntimeHostStatus::HalError;
    pending_response_.active = false;
  }
  uim_operation_view_v1_t operation{};
  operation.struct_size = sizeof(operation);
  operation.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  uim_status_t op_status = uim_core_runtime_operation_status(
      runtime_, &cancel.operation_id, &operation);
  if (op_status != UIM_OK)
    return map_core_status(op_status);
  if (operation.state != UIM_OPERATION_STATE_OUTCOME_UNKNOWN) {
    op_status = uim_core_runtime_operation_mark_unknown(
        runtime_, &cancel.operation_id, UIM_OPERATION_UNKNOWN_REASON_HOST);
    if (op_status != UIM_OK && op_status != UIM_ERR_INVALID_STATE)
      return map_core_status(op_status);
  }
  ProviderCancelPlan plan{};
  ProviderEndpoint *endpoint = routes_.resolve(cancel.provider_id,
                                                cancel.operation_kind);
  if (endpoint == nullptr || !endpoint->plan_cancel(
          cancel.provider_id, cancel.operation_kind, cancel.sequence, &plan))
    return RuntimeHostStatus::ProviderError;
  if (plan.silent) {
    if (plan.delay_ns == 0U)
      *out_progress = false;
    else {
      ProviderResponsePlan late_ack{};
      late_ack.outcome = UIM_PROVIDER_OUTCOME_CANCELLED;
      late_ack.delay_ns = plan.delay_ns;
      RuntimeHostStatus scheduled = schedule_response(
          cancel.operation_id, cancel.sequence, late_ack, now_ns);
      if (scheduled != RuntimeHostStatus::Ok)
        return scheduled;
      *out_progress = true;
    }
    return RuntimeHostStatus::Ok;
  }
  ProviderResponsePlan response{};
  response.outcome = UIM_PROVIDER_OUTCOME_CANCELLED;
  response.delay_ns = plan.delay_ns;
  if (response.delay_ns != 0U) {
    RuntimeHostStatus scheduled = schedule_response(
        cancel.operation_id, cancel.sequence, response, now_ns);
    if (scheduled != RuntimeHostStatus::Ok)
      return scheduled;
  } else {
    op_status = uim_core_runtime_provider_respond(
        runtime_, &cancel.operation_id, UIM_PROVIDER_OUTCOME_CANCELLED, 0U,
        nullptr, 0U);
    if (op_status != UIM_OK)
      return map_core_status(op_status);
    increment(&metrics_.provider_responses);
  }
  *out_progress = true;
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus
SimulationRuntimeHost::drain_completions(std::uint64_t now_ns,
                                         bool *out_progress) noexcept {
  if (out_progress == nullptr)
    return RuntimeHostStatus::InvalidArgument;
  for (std::uint64_t i = 0U; i < config_.completion_capacity; ++i) {
    uim_completion_view_v1_t completion{};
    completion.struct_size = sizeof(completion);
    completion.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    const uim_status_t peek =
        uim_core_runtime_completion_peek(runtime_, &completion);
    if (peek == UIM_CORE_RUNTIME_ERR_EMPTY)
      break;
    if (peek != UIM_OK)
      return map_core_status(peek);
    uim_operation_view_v1_t operation{};
    operation.struct_size = sizeof(operation);
    operation.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    const uim_status_t op_status =
        uim_core_runtime_operation_status(runtime_, &completion.id, &operation);
    if (op_status != UIM_OK)
      return map_core_status(op_status);
    if (completion.terminal_state == UIM_OPERATION_STATE_SUCCEEDED) {
      if (completion.result_size != sizeof(std::int32_t) ||
          sample_count_ == samples_.size())
        return RuntimeHostStatus::Capacity;
    }
    if (completion.result_size > result_buffer_.size())
      return RuntimeHostStatus::Capacity;
    std::uint64_t required = 0U;
    const uim_status_t consumed = uim_core_runtime_completion_consume(
        runtime_, &completion.id, result_buffer_.data(), result_buffer_.size(),
        &required);
    if (consumed != UIM_OK)
      return map_core_status(consumed);
    increment(&metrics_.completions_consumed);
    if (completion.terminal_state == UIM_OPERATION_STATE_SUCCEEDED) {
      samples_[sample_tail_] = TemperatureSample{
          operation.sequence, now_ns, decode_i32_le(result_buffer_.data())};
      sample_tail_ = (sample_tail_ + 1U) % samples_.size();
      ++sample_count_;
      increment(&metrics_.samples_produced);
    }
    *out_progress = true;
  }
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus
SimulationRuntimeHost::deliver_pending_response(std::uint64_t now_ns,
                                                bool *out_progress) noexcept {
  if (!pending_response_.active || pending_response_.deadline_ns > now_ns)
    return RuntimeHostStatus::Ok;
  const PendingResponse response = pending_response_;
  pending_response_.active = false;
  const uim_status_t status = uim_core_runtime_provider_respond(
      runtime_, &response.operation_id, response.plan.outcome,
      response.plan.result_code,
      response.plan.result_size == 0U ? nullptr : response.plan.result.data(),
      response.plan.result_size);
  if (status != UIM_OK) {
    last_core_status_ = status;
    return map_core_status(status);
  }
  increment(&metrics_.provider_responses);
  if (response.plan.duplicate) {
    last_duplicate_response_status_ = uim_core_runtime_provider_respond(
        runtime_, &response.operation_id, response.plan.outcome,
        response.plan.result_code,
        response.plan.result_size == 0U ? nullptr : response.plan.result.data(),
        response.plan.result_size);
  }
  *out_progress = true;
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus SimulationRuntimeHost::schedule_response(
    const uim_operation_id_v1_t &operation_id, std::uint64_t sequence,
    const ProviderResponsePlan &plan, std::uint64_t now_ns) noexcept {
  if (pending_response_.active)
    return RuntimeHostStatus::Busy;
  if (plan.delay_ns > std::numeric_limits<std::uint64_t>::max() - now_ns)
    return RuntimeHostStatus::TimeOverflow;
  pending_response_.operation_id = operation_id;
  pending_response_.operation_sequence = sequence;
  pending_response_.deadline_ns = now_ns + plan.delay_ns;
  pending_response_.plan = plan;
  pending_response_.active = true;
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus SimulationRuntimeHost::arm_next_wake() noexcept {
  bool valid = core_wake_valid_;
  std::uint64_t deadline = core_wake_ns_;
  if (pending_response_.active &&
      (!valid || pending_response_.deadline_ns < deadline)) {
    valid = true;
    deadline = pending_response_.deadline_ns;
  }
  if (!valid) {
    return hal_.disarm_wake(config_.owner_key) == ClockTimerStatus::Ok
               ? RuntimeHostStatus::Ok
               : RuntimeHostStatus::HalError;
  }
  WakeToken token{};
  const ClockTimerStatus status =
      hal_.arm_wake(deadline, config_.owner_key, &token);
  if (status == ClockTimerStatus::Ok)
    return RuntimeHostStatus::Ok;
  if (status == ClockTimerStatus::Full)
    return RuntimeHostStatus::Capacity;
  if (status == ClockTimerStatus::PastDeadline)
    return RuntimeHostStatus::TimeOverflow;
  return RuntimeHostStatus::HalError;
}

RuntimeHostStatus SimulationRuntimeHost::release_terminal_source() noexcept {
  if (!source_active_)
    return RuntimeHostStatus::Ok;
  uim_periodic_source_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  const uim_status_t status =
      uim_core_runtime_periodic_source_status(runtime_, &source_id_, &view);
  if (status != UIM_OK)
    return map_core_status(status);
  if (!source_is_terminal(view.state))
    return RuntimeHostStatus::Ok;
  const uim_status_t released =
      uim_core_runtime_periodic_source_release(runtime_, &source_id_);
  if (released != UIM_OK)
    return map_core_status(released);
  source_active_ = false;
  return RuntimeHostStatus::Ok;
}

bool SimulationRuntimeHost::source_is_terminal(
    std::uint32_t state) const noexcept {
  return state == UIM_PERIODIC_SOURCE_STATE_STOPPED ||
         state == UIM_PERIODIC_SOURCE_STATE_FAILED ||
         state == UIM_PERIODIC_SOURCE_STATE_EXHAUSTED;
}

RuntimeHostStatus SimulationRuntimeHost::stop() noexcept {
  if (!opened_ || runtime_ == nullptr)
    return RuntimeHostStatus::Ok;
  if (!quiescing_) {
    const uim_status_t status = uim_core_runtime_quiesce(runtime_);
    if (status != UIM_OK)
      return map_core_status(status);
    quiescing_ = true;
  }
  if (source_active_) {
    const uim_status_t status =
        uim_core_runtime_periodic_source_stop(runtime_, &source_id_);
    if (status != UIM_OK)
      return map_core_status(status);
  }
  if (started_) {
    RuntimeHostStatus serviced = service_at(hal_.now_ns());
    if (serviced != RuntimeHostStatus::Ok)
      return serviced;
  }
  std::uint64_t cancelled = 0U;
  const uim_status_t timer_status =
      uim_core_runtime_cancel_timers(runtime_, &cancelled);
  if (timer_status != UIM_OK && timer_status != UIM_ERR_INVALID_STATE)
    return map_core_status(timer_status);
  RuntimeHostStatus release_status = release_terminal_source();
  if (release_status != RuntimeHostStatus::Ok)
    return release_status;
  if (source_active_ || pending_response_.active)
    return RuntimeHostStatus::Busy;
  if (provider_registered_) {
    if (capability_registered_)
      return RuntimeHostStatus::Ok;
    const uim_status_t unregistered = uim_core_runtime_provider_unregister(
        runtime_, provider_.provider_id());
    if (unregistered != UIM_OK)
      return unregistered == UIM_ERR_BUSY ? RuntimeHostStatus::Busy
                                          : map_core_status(unregistered);
    provider_registered_ = false;
  }
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus SimulationRuntimeHost::stop_periodic_source() noexcept {
  if (!opened_ || runtime_ == nullptr || !source_active_)
    return RuntimeHostStatus::Ok;
  const uim_status_t status =
      uim_core_runtime_periodic_source_stop(runtime_, &source_id_);
  if (status != UIM_OK) return map_core_status(status);
  return release_terminal_source();
}

RuntimeHostStatus SimulationRuntimeHost::close() noexcept {
  if (core_ == nullptr)
    return RuntimeHostStatus::Ok;
  if (runtime_ != nullptr) {
    RuntimeHostStatus stopped = stop();
    if (stopped != RuntimeHostStatus::Ok)
      return stopped;
    if (core_wake_valid_) {
      const ClockTimerStatus disarmed = hal_.disarm_wake(config_.owner_key);
      if (disarmed != ClockTimerStatus::Ok)
        return RuntimeHostStatus::HalError;
      core_wake_valid_ = false;
    }
    if (!started_) {
      const uim_status_t start_status = uim_core_start(core_);
      if (start_status != UIM_OK)
        return map_core_status(start_status);
    }
    if (config_.resource_management_enabled) {
      uim_core_resource_response_v1_t response{};
      response.struct_size = sizeof(response);
      response.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
      for (;;) {
        const uim_status_t drained =
            uim_core_runtime_resource_response_next(runtime_, &response);
        if (drained == UIM_CORE_RUNTIME_ERR_EMPTY) break;
        if (drained != UIM_OK) return map_core_status(drained);
        response.struct_size = sizeof(response);
        response.abi_version = UIM_CORE_RESOURCE_ABI_VERSION_1;
      }
    }
    const uim_status_t stop_status = uim_core_request_stop(core_);
    if (stop_status != UIM_OK)
      return map_core_status(stop_status);
    started_ = false;
    if (capability_registered_) {
      const uim_status_t released = uim_core_capability_release(
          runtime_, &temperature_capability_id_);
      if (released != UIM_OK)
        return released == UIM_ERR_BUSY ? RuntimeHostStatus::Busy
                                        : map_core_status(released);
      capability_registered_ = false;
      temperature_capability_id_ = {};
    }
    if (provider_registered_) {
      const uim_status_t unregistered = uim_core_runtime_provider_unregister(
          runtime_, provider_.provider_id());
      if (unregistered != UIM_OK)
        return unregistered == UIM_ERR_BUSY ? RuntimeHostStatus::Busy
                                            : map_core_status(unregistered);
      provider_registered_ = false;
    }
    const uim_status_t registry_closed =
        uim_core_runtime_provider_registry_close(runtime_);
    if (registry_closed != UIM_OK)
      return map_core_status(registry_closed);
    const uim_status_t closed = uim_core_runtime_close(&runtime_);
    if (closed != UIM_OK)
      return map_core_status(closed);
  }
  const uim_status_t destroyed = uim_core_destroy(&core_);
  if (destroyed != UIM_OK)
    return map_core_status(destroyed);
  if (allocator_context_ != nullptr) {
    metrics_.core_allocator_current_bytes = allocator_context_->current_bytes;
    metrics_.core_allocator_peak_bytes = allocator_context_->peak_bytes;
  }
  allocator_context_.reset();
  (void)routes_.remove(provider_.provider_id());
  opened_ = false;
  return RuntimeHostStatus::Ok;
}

RuntimeHostStatus SimulationRuntimeHost::replace_provider_endpoint(
    std::uint32_t operation_kind, ProviderEndpoint *endpoint) noexcept {
  if (!opened_ || runtime_ == nullptr || !provider_registered_ ||
      !config_.temperature_provider_enabled ||
      endpoint == nullptr || operation_kind == 0U ||
      routes_.resolve(provider_.provider_id(), config_.operation_kind) == nullptr)
    return RuntimeHostStatus::InvalidState;
  uim_provider_descriptor_v1_t descriptor{};
  descriptor.struct_size = sizeof(descriptor);
  descriptor.abi_version = UIM_PROVIDER_REGISTRY_ABI_VERSION_1;
  descriptor.logical_provider_id = provider_.provider_id();
  descriptor.operation_kind_count = 1U;
  descriptor.operation_kinds[0] = operation_kind;
  const uim_status_t core_status = uim_core_runtime_provider_replace(
      runtime_, provider_.provider_id(), &descriptor);
  if (core_status != UIM_OK) {
    last_core_status_ = core_status;
    return core_status == UIM_ERR_BUSY ? RuntimeHostStatus::Busy
                                       : map_core_status(core_status);
  }
  /* Existing route slot and valid inputs make this allocation-free commit
     deterministic under the Host's documented external serialization. */
  if (!routes_.replace(provider_.provider_id(), operation_kind, endpoint)) {
    last_core_status_ = UIM_ERR_INTERNAL;
    return RuntimeHostStatus::CoreError;
  }
  config_.operation_kind = operation_kind;
  return RuntimeHostStatus::Ok;
}

bool SimulationRuntimeHost::take_sample(TemperatureSample *out) noexcept {
  if (out == nullptr || sample_count_ == 0U)
    return false;
  *out = samples_[sample_head_];
  sample_head_ = (sample_head_ + 1U) % samples_.size();
  --sample_count_;
  return true;
}

std::size_t SimulationRuntimeHost::pending_samples() const noexcept {
  return sample_count_;
}

std::uint64_t SimulationRuntimeHost::owner_key() const noexcept {
  return config_.owner_key;
}
bool SimulationRuntimeHost::is_open() const noexcept { return opened_; }
std::int32_t SimulationRuntimeHost::last_core_status() const noexcept {
  return last_core_status_;
}
std::int32_t
SimulationRuntimeHost::last_duplicate_response_status() const noexcept {
  return last_duplicate_response_status_;
}
RuntimeHostMetrics SimulationRuntimeHost::metrics() const noexcept {
  RuntimeHostMetrics result = metrics_;
  if (allocator_context_ != nullptr) {
    result.core_allocator_current_bytes = allocator_context_->current_bytes;
    result.core_allocator_peak_bytes = allocator_context_->peak_bytes;
  }
  if (runtime_ != nullptr && config_.routing_enabled) {
    result.routing.struct_size = sizeof(result.routing);
    result.routing.abi_version = UIM_CORE_ROUTING_ABI_VERSION_1;
    (void)uim_core_runtime_routing_metrics(runtime_, &result.routing);
  }
  return result;
}

std::uint64_t SimulationRuntimeHost::owned_storage_bytes() const noexcept {
  const auto add = [](std::uint64_t *total, std::uint64_t amount) {
    if (amount > std::numeric_limits<std::uint64_t>::max() - *total)
      *total = std::numeric_limits<std::uint64_t>::max();
    else
      *total += amount;
  };
  const auto product = [](std::size_t count, std::size_t item_size) {
    if (item_size != 0U && count >
            std::numeric_limits<std::uint64_t>::max() / item_size)
      return std::numeric_limits<std::uint64_t>::max();
    return static_cast<std::uint64_t>(count) *
           static_cast<std::uint64_t>(item_size);
  };
  std::uint64_t total = static_cast<std::uint64_t>(sizeof(*this));
  add(&total, product(request_buffer_.capacity(), sizeof(unsigned char)));
  add(&total, product(result_buffer_.capacity(), sizeof(unsigned char)));
  add(&total, product(samples_.capacity(), sizeof(TemperatureSample)));
  add(&total, product(config_.trusted_devices.capacity(),
                      sizeof(uim_identity_trusted_device_v1_t)));
  add(&total, product(config_.remote_capability_allowed_peers.capacity(),
                      sizeof(uim_core_remote_capability_peer_v1_t)));
  add(&total, product(config_.resource_allowed_peers.capacity(),
                      sizeof(uim_core_resource_peer_v1_t)));
  add(&total, routes_.backing_storage_bytes());
  if (allocator_context_ != nullptr)
    add(&total, static_cast<std::uint64_t>(sizeof(AllocatorContext)));
  return total;
}

bool SimulationRuntimeHost::messaging_enabled() const noexcept {
  return config_.messaging_enabled && runtime_ != nullptr;
}

uim_status_t SimulationRuntimeHost::send_message(
    std::uint64_t destination, std::uint32_t type, const void *payload,
    std::uint64_t payload_size, uim_core_message_id_v1_t *out_id) noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_message_send(runtime_, destination, type, payload,
                                       payload_size, out_id);
}

uim_status_t SimulationRuntimeHost::send_routed_message(
    const std::uint8_t destination_device_id[
        UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    std::uint32_t type, const void *payload, std::uint64_t payload_size,
    uim_core_message_id_v1_t *out_id) noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled ||
      !config_.routing_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_routed_message_send(runtime_, destination_device_id,
      type, payload, payload_size, out_id);
}

const std::array<std::uint8_t, UIM_CORE_IDENTITY_DEVICE_ID_BYTES> &
SimulationRuntimeHost::device_id() const noexcept {
  return config_.device_id;
}

uim_status_t SimulationRuntimeHost::peek_message(
    uim_core_message_view_v1_t *out_view, void *frame,
    std::uint64_t frame_capacity, std::uint64_t *out_required) const noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_message_outbound_peek(
      runtime_, out_view, frame, frame_capacity, out_required);
}

uim_status_t SimulationRuntimeHost::consume_message(
    const uim_core_message_id_v1_t *id) noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_message_outbound_consume(runtime_, id);
}

uim_status_t SimulationRuntimeHost::deliver_message(
    const void *frame, std::uint64_t frame_size) noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_message_deliver(runtime_, frame, frame_size);
}

uim_status_t SimulationRuntimeHost::deliver_message_at(
    const void *frame, std::uint64_t frame_size,
    const uim_time_point_v1_t *received_at) noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled)
    return UIM_ERR_INVALID_STATE;
  const uim_status_t delivered = uim_core_runtime_message_deliver_at(
      runtime_, frame, frame_size, received_at);
  if (delivered != UIM_OK || !started_ ||
      config_.periodic_sampling_enabled)
    return delivered;
  /* Message delivery is a Core work source even when this Host has no
     periodic Timer. Coalesce it into the current DES instant. If the bounded
     scheduler is full, retain the work for the Session's post-delivery
     service fallback rather than miscounting an enqueued frame as dropped. */
  if (!core_wake_valid_ || received_at->nanoseconds < core_wake_ns_) {
    core_wake_valid_ = true;
    core_wake_ns_ = received_at->nanoseconds;
  }
  if (arm_next_wake() != RuntimeHostStatus::Ok)
    pending_delivery_service_ = true;
  return UIM_OK;
}

bool SimulationRuntimeHost::has_pending_delivery_service() const noexcept {
  return pending_delivery_service_;
}

RuntimeHostStatus SimulationRuntimeHost::service_pending_delivery() noexcept {
  if (!pending_delivery_service_)
    return RuntimeHostStatus::InvalidState;
  pending_delivery_service_ = false;
  const RuntimeHostStatus status = service_at(hal_.now_ns());
  if (status == RuntimeHostStatus::Capacity)
    pending_delivery_service_ = true;
  return status;
}

uim_status_t SimulationRuntimeHost::identity_poll(
    const uim_time_point_v1_t *now) noexcept {
  if (runtime_ == nullptr || !config_.identity_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_identity_poll(runtime_, now);
}

uim_status_t SimulationRuntimeHost::transport_ready(
    std::uint64_t now_ns) noexcept {
  if (runtime_ == nullptr) return UIM_ERR_INVALID_STATE;
  if (!config_.routing_enabled) return UIM_OK;
  const uim_time_point_v1_t now =
      time_point(now_ns, config_.time_domain_id, config_.epoch_id);
  const uim_status_t status = uim_core_runtime_identity_poll(runtime_, &now);
  last_core_status_ = status;
  return status;
}

uim_status_t SimulationRuntimeHost::identity_wake(
    const uim_time_point_v1_t *now) noexcept {
  if (runtime_ == nullptr) return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_identity_wake(runtime_, now);
}

uim_status_t SimulationRuntimeHost::remote_capability_query(
    const std::uint8_t peer_device_id[UIM_CORE_IDENTITY_DEVICE_ID_BYTES],
    std::uint32_t cursor, const uim_time_point_v1_t *now,
    std::uint64_t *out_request_id) noexcept {
  if (runtime_ == nullptr || !config_.remote_capability_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_remote_capability_query(runtime_, peer_device_id,
                                                   cursor, now, out_request_id);
}

uim_status_t SimulationRuntimeHost::remote_capability_invoke(
    const uim_remote_capability_reference_v1_t *reference,
    std::uint32_t operation_kind, const uim_time_point_v1_t *now,
    std::uint64_t *out_request_id) noexcept {
  if (runtime_ == nullptr || !config_.remote_capability_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_remote_capability_invoke(runtime_, reference,
      operation_kind, now, out_request_id);
}

uim_status_t SimulationRuntimeHost::remote_capability_retry(
    std::uint64_t request_id, const uim_time_point_v1_t *now) noexcept {
  if (runtime_ == nullptr || !config_.remote_capability_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_remote_capability_retry(runtime_, request_id, now);
}

uim_status_t SimulationRuntimeHost::remote_capability_response_next(
    uim_core_remote_capability_response_v1_t *out) noexcept {
  if (runtime_ == nullptr || !config_.remote_capability_enabled)
    return UIM_ERR_INVALID_STATE;
  const uim_status_t status =
      uim_core_runtime_remote_capability_response_next(runtime_, out);
  if (status == UIM_OK && out != nullptr &&
      out->response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1)
    increment(&metrics_.internal_completions_consumed);
  return status;
}

uim_status_t SimulationRuntimeHost::capability_count(
    std::uint64_t *out_count) const noexcept {
  if (runtime_ == nullptr) return UIM_ERR_INVALID_STATE;
  return uim_core_capability_count(runtime_, out_count);
}

uim_status_t SimulationRuntimeHost::capability_at(
    std::uint64_t index, uim_capability_id_v1_t *out_id,
    uim_capability_view_v1_t *out_view) const noexcept {
  if (runtime_ == nullptr) return UIM_ERR_INVALID_STATE;
  return uim_core_capability_at(runtime_, index, out_id, out_view);
}

uim_status_t SimulationRuntimeHost::remote_capability_cache_count(
    const uim_time_point_v1_t *now, std::uint64_t *out_count) const noexcept {
  if (runtime_ == nullptr) return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_remote_capability_cache_count(runtime_, now,
                                                         out_count);
}

uim_status_t SimulationRuntimeHost::remote_capability_cache_at(
    const uim_time_point_v1_t *now, std::uint64_t index,
    uim_core_remote_capability_cache_entry_v1_t *out_entry) const noexcept {
  if (runtime_ == nullptr) return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_remote_capability_cache_at(runtime_, now, index,
                                                      out_entry);
}

uim_status_t SimulationRuntimeHost::resource_snapshot(
    uim_core_resource_snapshot_v1_t *out) const noexcept {
  if (runtime_ == nullptr || !config_.resource_management_enabled)
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now = time_point(hal_.now_ns(), config_.time_domain_id,
                                       config_.epoch_id);
  return uim_core_runtime_resource_snapshot(runtime_, &now, out);
}

uim_status_t SimulationRuntimeHost::resource_query(const std::uint8_t *peer,
    std::uint64_t *out_id) noexcept {
  if (runtime_ == nullptr || !config_.resource_management_enabled)
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now = time_point(hal_.now_ns(), config_.time_domain_id,
                                       config_.epoch_id);
  return uim_core_runtime_resource_query(runtime_, peer, &now, out_id);
}

uim_status_t SimulationRuntimeHost::resource_response_next(
    uim_core_resource_response_v1_t *out) noexcept {
  if (runtime_ == nullptr || !config_.resource_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_resource_response_next(runtime_, out);
}

uim_status_t SimulationRuntimeHost::resource_cache_count(
    std::uint64_t *out_count) const noexcept {
  if (runtime_ == nullptr || !config_.resource_management_enabled)
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now = time_point(hal_.now_ns(), config_.time_domain_id,
                                       config_.epoch_id);
  return uim_core_runtime_resource_cache_count(runtime_, &now, out_count);
}

uim_status_t SimulationRuntimeHost::resource_cache_at(std::uint64_t index,
    uim_core_resource_cache_entry_v1_t *out_entry) const noexcept {
  if (runtime_ == nullptr || !config_.resource_management_enabled)
    return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now = time_point(hal_.now_ns(), config_.time_domain_id,
                                       config_.epoch_id);
  return uim_core_runtime_resource_cache_at(runtime_, &now, index, out_entry);
}

uim_status_t SimulationRuntimeHost::task_submit(
    const uim_task_descriptor_v1_t *descriptor, uim_task_id_v1_t *out) noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_task_submit(runtime_, descriptor, out);
}

uim_status_t SimulationRuntimeHost::task_query(
    const uim_task_id_v1_t *id, uim_task_view_v1_t *out) const noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_task_query(runtime_, id, out);
}

uim_status_t SimulationRuntimeHost::task_assign_remote(
    const uim_task_id_v1_t *id, uim_task_assignment_v1_t *out) noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled || id == nullptr ||
      out == nullptr) return UIM_ERR_INVALID_STATE;
  uim_time_point_v1_t now = time_point(hal_.now_ns(), config_.time_domain_id,
                                       config_.epoch_id);
  return uim_core_task_assign_remote(runtime_, id, &now, out);
}

uim_status_t SimulationRuntimeHost::task_assignment_query(
    const uim_task_id_v1_t *id, uim_task_assignment_v1_t *out) const noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_task_assignment_query(runtime_, id, out);
}

uim_status_t SimulationRuntimeHost::task_cancel(
    const uim_task_id_v1_t *id) noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_task_cancel(runtime_, id);
}

uim_status_t SimulationRuntimeHost::task_result_consume(
    const uim_task_id_v1_t *id, void *result, std::uint64_t capacity,
    std::uint64_t *required) noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_task_result_consume(runtime_, id, result, capacity, required);
}

uim_status_t SimulationRuntimeHost::task_release(
    const uim_task_id_v1_t *id) noexcept {
  if (runtime_ == nullptr || !config_.task_management_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_task_release(runtime_, id);
}

uim_status_t SimulationRuntimeHost::identity_neighbor_count(
    const uim_time_point_v1_t *now, std::uint64_t *out_count) const noexcept {
  if (runtime_ == nullptr || !config_.identity_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_identity_neighbor_count(runtime_, now, out_count);
}

uim_status_t SimulationRuntimeHost::identity_neighbor_at(
    const uim_time_point_v1_t *now, std::uint64_t index,
    uim_core_identity_neighbor_v1_t *out_neighbor) const noexcept {
  if (runtime_ == nullptr || !config_.identity_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_identity_neighbor_at(runtime_, now, index,
                                               out_neighbor);
}

uim_status_t SimulationRuntimeHost::receive_authenticated_message(
    uim_core_authenticated_message_view_v1_t *out_view, void *payload,
    std::uint64_t payload_capacity, std::uint64_t *out_required) noexcept {
  if (runtime_ == nullptr || !config_.identity_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_authenticated_message_receive(
      runtime_, out_view, payload, payload_capacity, out_required);
}

uim_status_t SimulationRuntimeHost::receive_message(
    uim_core_message_view_v1_t *out_view, void *payload,
    std::uint64_t payload_capacity, std::uint64_t *out_required) noexcept {
  if (runtime_ == nullptr || !config_.messaging_enabled)
    return UIM_ERR_INVALID_STATE;
  return uim_core_runtime_message_receive(runtime_, out_view, payload,
                                          payload_capacity, out_required);
}

RuntimeHostStatus
SimulationRuntimeHost::map_core_status(uim_status_t status) noexcept {
  if (status == UIM_OK)
    return RuntimeHostStatus::Ok;
  if (status == UIM_ERR_BUSY)
    return RuntimeHostStatus::Busy;
  if (status == UIM_ERR_INVALID_STATE)
    return RuntimeHostStatus::InvalidState;
  if (status == UIM_ERR_INVALID_ARGUMENT || status == UIM_ERR_ABI_MISMATCH ||
      status == UIM_ERR_OUTPUT_NOT_EMPTY)
    return RuntimeHostStatus::InvalidArgument;
  if (status == UIM_ERR_OUT_OF_MEMORY || status == UIM_ERR_BUDGET_EXCEEDED ||
      status == UIM_CORE_RUNTIME_ERR_EXHAUSTED ||
      status == UIM_CORE_RUNTIME_ERR_QUEUE_FULL)
    return RuntimeHostStatus::Capacity;
  return RuntimeHostStatus::CoreError;
}

uim_time_point_v1_t
SimulationRuntimeHost::time_point(std::uint64_t now, std::uint64_t domain,
                                  std::uint64_t epoch) noexcept {
  uim_time_point_v1_t point{};
  point.struct_size = sizeof(point);
  point.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  point.time_domain_id = domain;
  point.epoch_id = epoch;
  point.nanoseconds = now;
  return point;
}

} // namespace uim::platforms::simulation
