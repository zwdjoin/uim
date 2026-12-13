#include "des_loop.hpp"
#include "runtime_host.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {
using uim::platforms::simulation::RuntimeHostConfig;
using uim::platforms::simulation::RuntimeHostStatus;
using uim::platforms::simulation::SimulationClockTimerHal;
using uim::platforms::simulation::SimulationRuntimeHost;
using uim::platforms::simulation::TemperatureSample;
using uim::platforms::simulation::VirtualTemperatureProvider;
using uim::platforms::simulation::VirtualTemperatureProviderConfig;
using uim::sim::DesLoop;
using uim::sim::DesStatus;
using uim::sim::DispatchStatus;

struct Hosts {
  std::array<SimulationRuntimeHost *, 2> hosts{};
  SimulationClockTimerHal *hal = nullptr;
  std::size_t count = 0;
};

DispatchStatus dispatch(std::uint64_t event_key, void *context) noexcept {
  auto *hosts = static_cast<Hosts *>(context);
  std::uint64_t owner = 0;
  if (hosts->hal->consume_wake_event(event_key, &owner) !=
      uim::platforms::simulation::ClockTimerStatus::Ok) {
    return DispatchStatus::Failed;
  }
  for (std::size_t i = 0; i < hosts->count; ++i) {
    if (hosts->hosts[i]->owner_key() == owner) {
      const RuntimeHostStatus status = hosts->hosts[i]->on_wake();
      return status == RuntimeHostStatus::Ok ? DispatchStatus::Ok
                                             : DispatchStatus::Failed;
    }
  }
  return DispatchStatus::Failed;
}

RuntimeHostStatus run_to(DesLoop &loop, Hosts &hosts, std::uint64_t end,
                         std::size_t event_budget = 1000U) {
  const auto result = loop.run_until(end, event_budget, dispatch, &hosts);
  return result.status == DesStatus::Ok ? RuntimeHostStatus::Ok
                                        : RuntimeHostStatus::CoreError;
}

RuntimeHostConfig host_config(std::uint64_t owner, std::uint64_t domain = 1,
                              std::uint64_t epoch = 1) {
  RuntimeHostConfig config{};
  config.owner_key = owner;
  config.time_domain_id = domain;
  config.epoch_id = epoch;
  config.first_deadline_ns = 10U;
  config.period_ns = 10U;
  config.event_capacity = 8U;
  config.max_event_payload_bytes = 64U;
  config.timer_capacity = 1U;
  config.operation_capacity = 1U;
  config.completion_capacity = 1U;
  config.max_request_bytes = 1U;
  config.max_result_bytes = 4U;
  config.max_timer_events_per_poll = 4U;
  config.sample_capacity = 8U;
  config.service_iteration_limit = 8U;
  config.operation_kind = 7U;
  return config;
}

std::vector<TemperatureSample> take_samples(SimulationRuntimeHost &host) {
  std::vector<TemperatureSample> result;
  TemperatureSample sample{};
  while (host.take_sample(&sample))
    result.push_back(sample);
  return result;
}

void test_single_core_closed_loop_and_failure() {
  DesLoop loop(0U, 32U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 101U;
  provider_config.delayed_sequence = 1U;
  provider_config.delay_ns = 5U;
  provider_config.duplicate_sequence = 1U;
  provider_config.failure_sequence = 3U;
  VirtualTemperatureProvider provider(provider_config);
  SimulationRuntimeHost host(hal, provider, host_config(11U));
  assert(host.open() == RuntimeHostStatus::Ok);
  assert(host.start() == RuntimeHostStatus::Ok);
  Hosts hosts{{&host, nullptr}, &hal, 1U};
  assert(run_to(loop, hosts, 14U) == RuntimeHostStatus::Ok);
  assert(take_samples(host).empty());
  assert(run_to(loop, hosts, 15U) == RuntimeHostStatus::Ok);
  assert(host.last_duplicate_response_status() != UIM_OK);
  auto samples = take_samples(host);
  assert(samples.size() == 1U);
  assert(samples[0].operation_sequence == 1U &&
         samples[0].milli_celsius == 20000);
  assert(run_to(loop, hosts, 24U) == RuntimeHostStatus::Ok);
  assert(take_samples(host).empty());
  assert(run_to(loop, hosts, 25U) == RuntimeHostStatus::Ok);
  samples = take_samples(host);
  assert(samples.size() == 1U);
  assert(samples[0].operation_sequence == 2U &&
         samples[0].milli_celsius == 20250);
  assert(run_to(loop, hosts, 100U) == RuntimeHostStatus::Ok);
  assert(take_samples(host).empty());
  assert(host.stop() == RuntimeHostStatus::Ok);
  assert(host.close() == RuntimeHostStatus::Ok);
}

void test_two_instance_isolation() {
  DesLoop loop(0U, 32U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 2U);
  VirtualTemperatureProviderConfig a_config{};
  a_config.provider_id = 201U;
  a_config.initial_milli_celsius = 18000;
  VirtualTemperatureProviderConfig b_config{};
  b_config.provider_id = 202U;
  b_config.initial_milli_celsius = 26000;
  VirtualTemperatureProvider a_provider(a_config);
  VirtualTemperatureProvider b_provider(b_config);
  SimulationRuntimeHost a(hal, a_provider, host_config(21U, 5U, 8U));
  SimulationRuntimeHost b(hal, b_provider, host_config(22U, 5U, 8U));
  assert(a.open() == RuntimeHostStatus::Ok);
  assert(b.open() == RuntimeHostStatus::Ok);
  assert(a.start() == RuntimeHostStatus::Ok);
  assert(b.start() == RuntimeHostStatus::Ok);
  Hosts hosts{{&a, &b}, &hal, 2U};
  assert(run_to(loop, hosts, 10U) == RuntimeHostStatus::Ok);
  const auto a_samples = take_samples(a);
  const auto b_samples = take_samples(b);
  assert(a_samples.size() == 1U && b_samples.size() == 1U);
  assert(a_samples[0].milli_celsius == 18000);
  assert(b_samples[0].milli_celsius == 26000);
  assert(a_samples[0].operation_sequence == 1U &&
         b_samples[0].operation_sequence == 1U);
  assert(a.stop() == RuntimeHostStatus::Ok);
  assert(b.stop() == RuntimeHostStatus::Ok);
  assert(a.close() == RuntimeHostStatus::Ok);
  assert(b.close() == RuntimeHostStatus::Ok);
}

void test_unknown_retained_until_delayed_cancel_ack() {
  DesLoop loop(0U, 32U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 301U;
  provider_config.delayed_sequence = 1U;
  provider_config.delay_ns = 100U;
  provider_config.cancel_silent_sequence = 1U;
  provider_config.late_cancel_ack_delay_ns = 15U;
  VirtualTemperatureProvider provider(provider_config);
  SimulationRuntimeHost host(hal, provider, host_config(31U));
  assert(host.open() == RuntimeHostStatus::Ok);
  assert(host.start() == RuntimeHostStatus::Ok);
  Hosts hosts{{&host, nullptr}, &hal, 1U};
  assert(run_to(loop, hosts, 10U) == RuntimeHostStatus::Ok);
  assert(host.stop() == RuntimeHostStatus::Busy);
  assert(host.close() == RuntimeHostStatus::Busy);
  assert(run_to(loop, hosts, 25U) == RuntimeHostStatus::Ok);
  assert(host.close() == RuntimeHostStatus::Ok);
}

std::vector<TemperatureSample> deterministic_run() {
  DesLoop loop(0U, 32U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 401U;
  provider_config.failure_sequence = 4U;
  VirtualTemperatureProvider provider(provider_config);
  SimulationRuntimeHost host(hal, provider, host_config(41U));
  assert(host.open() == RuntimeHostStatus::Ok);
  assert(host.start() == RuntimeHostStatus::Ok);
  Hosts hosts{{&host, nullptr}, &hal, 1U};
  assert(run_to(loop, hosts, 100U) == RuntimeHostStatus::Ok);
  const auto samples = take_samples(host);
  assert(samples.size() == 3U);
  assert(host.stop() == RuntimeHostStatus::Ok);
  assert(host.close() == RuntimeHostStatus::Ok);
  return samples;
}

void test_deterministic_replay() {
  const auto first = deterministic_run();
  const auto second = deterministic_run();
  assert(first.size() == second.size());
  for (std::size_t i = 0U; i < first.size(); ++i) {
    assert(first[i].operation_sequence == second[i].operation_sequence);
    assert(first[i].milli_celsius == second[i].milli_celsius);
  }
}

void test_sample_capacity_backpressure_preserves_completion() {
  DesLoop loop(0U, 16U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 451U;
  VirtualTemperatureProvider provider(provider_config);
  RuntimeHostConfig config = host_config(45U);
  config.sample_capacity = 1U;
  SimulationRuntimeHost host(hal, provider, config);
  assert(host.open() == RuntimeHostStatus::Ok);
  assert(host.start() == RuntimeHostStatus::Ok);
  Hosts hosts{{&host, nullptr}, &hal, 1U};
  assert(run_to(loop, hosts, 10U) == RuntimeHostStatus::Ok);

  /* Leave sample one unread so the bounded result ring fills at the next tick.
   */
  const auto due = loop.run_until(20U, 16U, dispatch, &hosts);
  assert(due.status == DesStatus::DispatchFailed);
  TemperatureSample sample{};
  assert(host.take_sample(&sample) && sample.operation_sequence == 1U);

  /* The full ring left completion two in Core; freeing space lets Host consume
   * it. */
  assert(host.service() == RuntimeHostStatus::Ok);
  assert(host.take_sample(&sample) && sample.operation_sequence == 2U);
  assert(host.stop() == RuntimeHostStatus::Ok);
  assert(host.close() == RuntimeHostStatus::Ok);
}

void test_uint64_virtual_time_near_max() {
  constexpr std::uint64_t start = UINT64_MAX - 4U;
  DesLoop loop(start - 2U, 16U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 481U;
  VirtualTemperatureProvider provider(provider_config);
  RuntimeHostConfig config = host_config(48U, 91U, 17U);
  config.first_deadline_ns = start;
  config.period_ns = 1U;
  SimulationRuntimeHost host(hal, provider, config);
  assert(host.open() == RuntimeHostStatus::Ok);
  assert(host.start() == RuntimeHostStatus::Ok);
  Hosts hosts{{&host, nullptr}, &hal, 1U};
  assert(run_to(loop, hosts, start + 1U) == RuntimeHostStatus::Ok);
  const auto samples = take_samples(host);
  assert(samples.size() == 2U);
  assert(samples[0].operation_sequence == 1U);
  assert(samples[1].operation_sequence == 2U);
  assert(loop.clock().now_ns() == start + 1U);
  assert(host.stop() == RuntimeHostStatus::Ok);
  assert(host.close() == RuntimeHostStatus::Ok);
}

void test_core_budget_exhaustion_is_reported() {
  DesLoop loop(0U, 4U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 501U;
  VirtualTemperatureProvider provider(provider_config);
  RuntimeHostConfig config = host_config(51U);
  config.allocator_budget_bytes = 1U;
  SimulationRuntimeHost host(hal, provider, config);
  assert(host.open() == RuntimeHostStatus::Capacity);
  assert(!host.is_open());
  assert(host.last_core_status() == UIM_ERR_BUDGET_EXCEEDED ||
         host.last_core_status() == UIM_ERR_OUT_OF_MEMORY);
  assert(host.close() == RuntimeHostStatus::Ok);
}
} // namespace

int main() {
  test_single_core_closed_loop_and_failure();
  test_two_instance_isolation();
  test_unknown_retained_until_delayed_cancel_ack();
  test_deterministic_replay();
  test_core_budget_exhaustion_is_reported();
  test_sample_capacity_backpressure_preserves_completion();
  test_uint64_virtual_time_near_max();
  std::cout << "simulation Runtime Host tests passed\n";
  return 0;
}
