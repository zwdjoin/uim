#include "runtime_session.hpp"

#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <iostream>

namespace {
using namespace uim::platforms::simulation;

void drain_samples(SimulationRuntimeSession &session, std::size_t devices) {
  TemperatureSample sample{};
  for (std::size_t i = 0U; i < devices; ++i)
    while (session.take_sample(i, &sample)) {}
}

void stop_and_close(SimulationRuntimeSession &session,
                    std::size_t devices) {
  drain_samples(session, devices);
  RuntimeSessionStatus status = session.request_stop();
  for (std::uint32_t attempt = 0U;
       status == RuntimeSessionStatus::Busy && attempt < 20U; ++attempt) {
    drain_samples(session, devices);
    assert(session.run_until(session.now_ns() + 1U) == RuntimeSessionStatus::Ok);
    status = session.request_stop();
  }
  assert(status == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_multihop_resource_query_and_separate_simulator_inputs() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 4U;
  config.topology = RuntimeTopologyKind::Chain;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.resource_management_enabled = true;
  config.resource_query_grants.emplace_back(0U, 1U);
  config.resource_query_grants.emplace_back(0U, 2U);
  config.resource_query_grants.emplace_back(0U, 3U);
  config.resource_cache_capacity_per_device = 2U;
  config.network_latency_ns = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 1000U;
  config.virtual_energy.idle_power_uw = 1000000000U;
  config.virtual_energy.tx_uj_per_frame = 2U;
  config.virtual_energy.rx_uj_per_delivered_frame = 3U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);

  uim_core_resource_snapshot_v1_t local{};
  assert(session.resource_snapshot(2U, &local) == UIM_OK);
  assert(local.runtime_state == UIM_STATE_RUNNING &&
         local.memory_budget_bytes == config.allocator_budget_bytes &&
         local.memory_committed_bytes <= local.memory_budget_bytes &&
         local.operation_capacity != 0U && local.capability_capacity == 1U &&
         local.capability_count == 0U);

  std::uint64_t request_id = 0U;
  assert(session.resource_query(0U, 2U, &request_id) == UIM_OK &&
         request_id != 0U);
  assert(session.run_until(120U) == RuntimeSessionStatus::Ok);
  uim_core_resource_response_v1_t response{};
  assert(session.resource_response_next(0U, &response) == UIM_OK);
  assert(response.status == UIM_CORE_RESOURCE_STATUS_OK &&
         response.request_id == request_id &&
         response.snapshot.runtime_state == UIM_STATE_RUNNING &&
         response.snapshot.memory_available_bytes <=
             response.snapshot.memory_budget_bytes &&
         response.source_session_generation == config.network_session_generation);
  assert(session.resource_cache_count(0U, &request_id) == UIM_OK &&
         request_id == 1U);
  uim_core_resource_cache_entry_v1_t cached{};
  assert(session.resource_cache_at(0U, 0U, &cached) == UIM_OK);
  assert(cached.availability == UIM_CORE_RESOURCE_AVAILABILITY_LAST_CONFIRMED_V1 &&
         cached.snapshot.memory_budget_bytes == config.allocator_budget_bytes &&
         cached.observed_at_ns <= session.now_ns() &&
         cached.expires_at_ns > session.now_ns());

  /* Filling an empty resource cache must use each free slot before evicting
     the oldest live peer snapshot. */
  for (const std::size_t peer : {1U, 1U, 3U}) {
    std::uint64_t additional_request = 0U;
    assert(session.resource_query(0U, peer, &additional_request) == UIM_OK);
    assert(session.run_until(session.now_ns() + 120U) == RuntimeSessionStatus::Ok);
    uim_core_resource_response_v1_t additional{};
    assert(session.resource_response_next(0U, &additional) == UIM_OK);
    assert(additional.request_id == additional_request &&
           additional.status == UIM_CORE_RESOURCE_STATUS_OK);
  }
  assert(session.resource_cache_count(0U, &request_id) == UIM_OK &&
         request_id == 2U);
  bool found_peer_one = false;
  bool found_peer_three = false;
  for (std::uint64_t index = 0U; index < request_id; ++index) {
    cached = {};
    assert(session.resource_cache_at(0U, index, &cached) == UIM_OK);
    found_peer_one = found_peer_one || cached.device_id[15] == 2U;
    found_peer_three = found_peer_three || cached.device_id[15] == 4U;
  }
  assert(found_peer_one && found_peer_three);

  /* Expired snapshots are reusable storage and disappear from query results. */
  assert(session.run_until(session.now_ns() + 1100U) == RuntimeSessionStatus::Ok);
  drain_samples(session, config.device_count);
  std::uint64_t refresh_request = 0U;
  assert(session.resource_query(0U, 1U, &refresh_request) == UIM_OK);
  assert(session.run_until(session.now_ns() + 120U) == RuntimeSessionStatus::Ok);
  uim_core_resource_response_v1_t refreshed{};
  assert(session.resource_response_next(0U, &refreshed) == UIM_OK &&
         refreshed.request_id == refresh_request &&
         refreshed.status == UIM_CORE_RESOURCE_STATUS_OK);
  assert(session.resource_cache_count(0U, &request_id) == UIM_OK &&
         request_id == 1U);

  /* Virtual energy and reachability are supplied by the Simulator as
     separate modeled inputs, never copied into the Core-authored snapshot. */
  RuntimeVirtualEnergyMetrics energy{};
  std::size_t direct_peers = 0U;
  assert(session.device_virtual_energy(0U, &energy) && energy.idle_uj > 0U);
  assert(session.network_direct_peer_count(0U, &direct_peers) && direct_peers == 1U);
  stop_and_close(session, config.device_count);
}

void test_resource_default_deny_and_configuration_bounds() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.resource_management_enabled = true;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  std::uint64_t request = 0U;
  assert(session.resource_query(0U, 1U, &request) == UIM_CORE_RESOURCE_ERR_ACCESS_DENIED);
  stop_and_close(session, config.device_count);

  SimulationRuntimeSession invalid;
  config.resource_request_timeout_ns = 0U;
  assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);
}
} // namespace

int main() {
  test_multihop_resource_query_and_separate_simulator_inputs();
  test_resource_default_deny_and_configuration_bounds();
  std::cout << "Distributed resource management: authenticated bounded query, "
               "multi-hop cache, default-deny, and separate virtual metrics passed\n";
  return 0;
}
