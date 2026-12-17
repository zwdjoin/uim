#include "runtime_session.hpp"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <system_error>
#include <string_view>

namespace {
using uim::platforms::simulation::RuntimeHostMetrics;
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStats;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::SimulationRuntimeSession;
using uim::platforms::simulation::TemperatureSample;

constexpr std::uint64_t kMaximumSamples = UINT64_C(1000000);
constexpr std::size_t kMaximumDevices = 100U;

template <typename T>
bool parse_integer(std::string_view text, T *out) noexcept {
  if (out == nullptr || text.empty())
    return false;
  T value{};
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
    return false;
  *out = value;
  return true;
}

bool parse_arguments(int argc, char **argv, RuntimeSessionConfig *config,
                     std::uint64_t *duration_ns) noexcept {
  if (config == nullptr || duration_ns == nullptr)
    return false;
  *duration_ns = 1000U;
  for (int i = 1; i < argc; ++i) {
    if (i + 1 >= argc)
      return false;
    const std::string_view option(argv[i]);
    const std::string_view value(argv[++i]);
    if (option == "--devices") {
      if (!parse_integer(value, &config->device_count))
        return false;
    } else if (option == "--duration-ns") {
      if (!parse_integer(value, duration_ns))
        return false;
    } else if (option == "--period-ns") {
      if (!parse_integer(value, &config->period_ns))
        return false;
    } else if (option == "--initial-millic") {
      if (!parse_integer(value, &config->initial_milli_celsius))
        return false;
    } else if (option == "--step-millic") {
      if (!parse_integer(value, &config->step_milli_celsius))
        return false;
    } else {
      return false;
    }
  }
  if (config->device_count == 0U || config->device_count > kMaximumDevices ||
      config->period_ns == 0U)
    return false;
  const std::uint64_t sample_count = *duration_ns / config->period_ns;
  if (sample_count > kMaximumSamples ||
      sample_count > kMaximumSamples / config->device_count)
    return false;
  const std::uint64_t total = sample_count * config->device_count;
  if (total >= std::numeric_limits<std::size_t>::max())
    return false;
  config->sample_capacity_per_device =
      static_cast<std::size_t>(sample_count == 0U ? 1U : sample_count);
  config->max_events_per_run = static_cast<std::size_t>(
      total + static_cast<std::uint64_t>(config->device_count));
  if (config->max_events_per_run == 0U)
    config->max_events_per_run = 1U;
  return true;
}

const char *status_name(RuntimeSessionStatus status) noexcept {
  switch (status) {
  case RuntimeSessionStatus::Ok: return "ok";
  case RuntimeSessionStatus::InvalidArgument: return "invalid_argument";
  case RuntimeSessionStatus::InvalidState: return "invalid_state";
  case RuntimeSessionStatus::Capacity: return "capacity";
  case RuntimeSessionStatus::Busy: return "busy";
  case RuntimeSessionStatus::ClockRegression: return "clock_regression";
  case RuntimeSessionStatus::EventBudgetExhausted:
    return "event_budget_exhausted";
  case RuntimeSessionStatus::DispatchError: return "dispatch_error";
  case RuntimeSessionStatus::NotNeighbor: return "not_neighbor";
  case RuntimeSessionStatus::HostError: return "host_error";
  }
  return "unknown";
}

int fail(const char *message, RuntimeSessionStatus status) {
  std::cerr << message << ": " << status_name(status) << '\n';
  return 1;
}
} // namespace

int main(int argc, char **argv) {
  RuntimeSessionConfig config{};
  std::uint64_t duration_ns = 0U;
  if (!parse_arguments(argc, argv, &config, &duration_ns)) {
    std::cerr << "usage: temperature_sampling_demo [--devices 1..100] "
                 "[--duration-ns N] [--period-ns N] [--initial-millic N] "
                 "[--step-millic N]\n";
    return 2;
  }
  if (duration_ns > std::numeric_limits<std::uint64_t>::max() -
                        config.initial_time_ns)
    return fail("duration overflows virtual time",
                RuntimeSessionStatus::InvalidArgument);

  SimulationRuntimeSession session;
  RuntimeSessionStatus status = session.open(config);
  if (status != RuntimeSessionStatus::Ok)
    return fail("session open failed", status);
  const auto wall_start = std::chrono::steady_clock::now();
  status = session.run_until(config.initial_time_ns + duration_ns);
  const auto wall_end = std::chrono::steady_clock::now();
  if (status != RuntimeSessionStatus::Ok)
    return fail("simulation failed", status);

  for (std::size_t device = 0U; device < config.device_count; ++device) {
    TemperatureSample sample{};
    while (session.take_sample(device, &sample)) {
      std::cout << "{\"type\":\"sample\",\"device\":" << device
                << ",\"event\":\"operation_completed\""
                << ",\"sequence\":" << sample.operation_sequence
                << ",\"virtual_time_ns\":" << sample.virtual_time_ns
                << ",\"milli_celsius\":" << sample.milli_celsius
                << "}\n";
    }
  }

  status = session.request_stop();
  if (status != RuntimeSessionStatus::Ok)
    return fail("session stop failed", status);
  const double wall_seconds =
      std::chrono::duration<double>(wall_end - wall_start).count();
  for (std::size_t device = 0U; device < config.device_count; ++device) {
    RuntimeHostMetrics metrics{};
    if (!session.device_metrics(device, &metrics))
      return fail("device metrics unavailable", RuntimeSessionStatus::InvalidState);
    std::cout << "{\"type\":\"device_stats\",\"device\":" << device
              << ",\"core_allocator_current_bytes\":"
              << metrics.core_allocator_current_bytes
              << ",\"core_allocator_peak_bytes\":"
              << metrics.core_allocator_peak_bytes
              << ",\"provider_requests\":" << metrics.provider_requests
              << ",\"provider_responses\":" << metrics.provider_responses
              << ",\"completions_consumed\":"
              << metrics.completions_consumed << "}\n";
  }
  status = session.close();
  if (status != RuntimeSessionStatus::Ok)
    return fail("session close failed", status);
  const RuntimeSessionStats stats = session.stats();
  std::cout << "{\"type\":\"session_stats\",\"configured_devices\":"
            << stats.configured_devices << ",\"cores_created\":"
            << stats.cores_created << ",\"cores_started\":"
            << stats.cores_started << ",\"cores_closed\":"
            << stats.cores_closed << ",\"events_dispatched\":"
            << stats.events_dispatched << ",\"provider_requests\":"
            << stats.provider_requests << ",\"provider_responses\":"
            << stats.provider_responses << ",\"completions_consumed\":"
            << stats.completions_consumed << ",\"samples_produced\":"
            << stats.samples_produced << ",\"sum_core_allocator_peak_bytes\":"
            << stats.sum_core_allocator_peak_bytes
            << ",\"time_domain_id\":" << config.time_domain_id
            << ",\"epoch_id\":" << config.epoch_id
            << ",\"memory_scope\":\"Core allocator callback request bytes; excludes Host, DES, HAL and process RSS\""
            << ",\"wall_seconds\":"
            << wall_seconds << ",\"virtual_time_ns\":" << session.now_ns()
            << ",\"close\":\"ok\"}\n";
  return 0;
}
