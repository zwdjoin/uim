#include "runtime_session.hpp"

#include <cassert>
#include <cstdint>

namespace {
using uim::platforms::simulation::RuntimeHostStatus;
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::SimulationRuntimeSession;
using uim::platforms::simulation::TemperatureSample;

void test_host_capacity_isolated_and_explicitly_recovered() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 10U;
  config.sample_capacity_per_device = 1U;
  config.max_events_per_run = 8U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(10U) == RuntimeSessionStatus::Ok);

  TemperatureSample sample{};
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 1U);

  /* Device 2's ring fills at t=20; Device 1 still completes its t=20 work. */
  assert(session.run_until(20U) == RuntimeSessionStatus::Capacity);
  assert(session.now_ns() == 20U);
  RuntimeHostStatus status = RuntimeHostStatus::Ok;
  assert(session.host_status(1U, &status));
  assert(status == RuntimeHostStatus::Ok);
  assert(session.host_status(2U, &status));
  assert(status == RuntimeHostStatus::Capacity);
  assert(!session.host_status(3U, &status));
  assert(!session.host_status(2U, nullptr));

  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 2U);
  assert(session.take_sample(1U, &sample));
  assert(sample.operation_sequence == 1U);
  assert(session.retry_host(3U) == RuntimeSessionStatus::InvalidArgument);
  assert(session.retry_host(2U) == RuntimeSessionStatus::Ok);
  assert(session.host_status(2U, &status) &&
         status == RuntimeHostStatus::Ok);
  assert(session.take_sample(1U, &sample));
  assert(sample.operation_sequence == 2U);

  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_created == 2U);
  assert(session.stats().cores_closed == 2U);
}
} // namespace

int main() { test_host_capacity_isolated_and_explicitly_recovered(); }
