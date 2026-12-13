#include "runtime_session.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

namespace {
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStats;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::SimulationRuntimeSession;
using uim::platforms::simulation::TemperatureSample;

void test_single_device_session_and_drain() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 1U;
  config.period_ns = 10U;
  config.sample_capacity_per_device = 4U;
  config.max_events_per_run = 16U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(30U) == RuntimeSessionStatus::Ok);

  RuntimeSessionStats stats = session.stats();
  assert(stats.configured_devices == 1U);
  assert(stats.cores_created == 1U && stats.cores_started == 1U);
  assert(stats.events_dispatched == 3U);
  assert(stats.provider_requests == 3U);
  assert(stats.provider_responses == 3U);
  assert(stats.completions_consumed == 3U);
  assert(stats.samples_produced == 3U);
  assert(stats.sum_core_allocator_peak_bytes > 0U);

  TemperatureSample sample{};
  for (std::uint64_t sequence = 1U; sequence <= 3U; ++sequence) {
    assert(session.take_sample(0U, &sample));
    assert(sample.operation_sequence == sequence);
    assert(sample.virtual_time_ns == sequence * 10U);
    assert(sample.milli_celsius ==
           20000 + static_cast<std::int32_t>((sequence - 1U) * 250U));
  }
  assert(!session.take_sample(0U, &sample));
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  stats = session.stats();
  assert(stats.cores_closed == 1U);
  assert(stats.core_allocator_current_bytes == 0U);
  assert(stats.sum_core_allocator_peak_bytes > 0U);
  assert(session.now_ns() == 30U);
}

void test_two_device_isolation_and_shared_time() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 5U;
  config.initial_milli_celsius = 17500;
  config.step_milli_celsius = 100;
  config.sample_capacity_per_device = 2U;
  config.max_events_per_run = 8U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(10U) == RuntimeSessionStatus::Ok);
  assert(session.now_ns() == 10U);
  const RuntimeSessionStats stats = session.stats();
  assert(stats.cores_created == 2U && stats.cores_started == 2U);
  assert(stats.events_dispatched == 4U);
  assert(stats.provider_requests == 4U && stats.provider_responses == 4U);
  assert(stats.completions_consumed == 4U && stats.samples_produced == 4U);

  TemperatureSample a{};
  TemperatureSample b{};
  assert(session.take_sample(0U, &a) && session.take_sample(1U, &b));
  assert(a.operation_sequence == 1U && b.operation_sequence == 1U);
  assert(a.virtual_time_ns == 5U && b.virtual_time_ns == 5U);
  assert(a.milli_celsius == 17500 && b.milli_celsius == 17500);
  assert(session.take_sample(0U, &a) && session.take_sample(1U, &b));
  assert(a.operation_sequence == 2U && b.operation_sequence == 2U);
  assert(a.virtual_time_ns == 10U && b.virtual_time_ns == 10U);
  assert(a.milli_celsius == 17600 && b.milli_celsius == 17600);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 2U);
}

void test_rejects_invalid_and_regressing_time() {
  SimulationRuntimeSession invalid;
  RuntimeSessionConfig config{};
  config.device_count = 101U;
  assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);

  config = RuntimeSessionConfig{};
  config.initial_time_ns = std::numeric_limits<std::uint64_t>::max() - 2U;
  config.period_ns = 3U;
  assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);

  SimulationRuntimeSession session;
  config = RuntimeSessionConfig{};
  config.period_ns = 10U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(5U) == RuntimeSessionStatus::Ok);
  assert(session.run_until(4U) == RuntimeSessionStatus::ClockRegression);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_full_sample_ring_recovers_on_next_run() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 1U;
  config.period_ns = 10U;
  config.sample_capacity_per_device = 1U;
  config.max_events_per_run = 8U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);

  assert(session.run_until(20U) == RuntimeSessionStatus::Capacity);
  assert(session.now_ns() == 20U);
  TemperatureSample sample{};
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 1U);

  /* run_until services the retained Core completion before advancing DES. */
  assert(session.run_until(30U) == RuntimeSessionStatus::Capacity);
  assert(session.now_ns() == 30U);
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 2U);
  assert(session.run_until(30U) == RuntimeSessionStatus::Ok);
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 3U);
  const RuntimeSessionStats stats = session.stats();
  assert(stats.provider_requests == 3U && stats.provider_responses == 3U);
  assert(stats.completions_consumed == 3U && stats.samples_produced == 3U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 1U);
}

void test_close_requires_samples_to_be_drained() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.period_ns = 10U;
  config.sample_capacity_per_device = 2U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(10U) == RuntimeSessionStatus::Ok);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Busy);
  TemperatureSample sample{};
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 1U);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 1U);
}
} // namespace

int main() {
  test_single_device_session_and_drain();
  test_two_device_isolation_and_shared_time();
  test_rejects_invalid_and_regressing_time();
  test_full_sample_ring_recovers_on_next_run();
  test_close_requires_samples_to_be_drained();
}
