#include "runtime_session.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

namespace {
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::RuntimeHostMetrics;
using uim::platforms::simulation::RuntimeTopologyKind;
using uim::platforms::simulation::SimulationRuntimeSession;
using uim::platforms::simulation::TemperatureSample;

void receive(SimulationRuntimeSession &session, std::uint32_t expected_type,
             const char *expected, std::size_t device_index = 2U) {
  std::array<unsigned char, 64U> payload{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(device_index, &view, payload.data(),
      payload.size(), &required) == UIM_OK);
  assert(view.message_type == expected_type);
  assert(required == std::strlen(expected));
  assert(std::memcmp(payload.data(), expected, required) == 0);
  uim_core_identity_neighbor_v1_t source{};
  source.struct_size = sizeof(source);
  source.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  assert(session.identity_neighbor_at(device_index, 0U, &source) == UIM_OK);
  assert(std::memcmp(view.source_device_id, source.device_id,
      UIM_CORE_IDENTITY_DEVICE_ID_BYTES) != 0);
}

void test_grid_discovery_drops_returned_origin_frame() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 4U;
  config.topology = RuntimeTopologyKind::Grid;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.network_latency_ns = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 100U;
  config.route_pending_timeout_ns = 200U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);

  constexpr char payload[] = "grid-origin-loop";
  assert(session.send_message(0U, 3U, 80U, payload,
      sizeof(payload) - 1U) == RuntimeSessionStatus::Ok);
  assert(session.run_until(300U) == RuntimeSessionStatus::Ok);
  receive(session, 80U, payload, 3U);
  std::uint64_t duplicate_drops = 0U;
  for (std::size_t device = 0U; device < config.device_count; ++device) {
    RuntimeHostMetrics metrics{};
    assert(session.device_metrics(device, &metrics));
    duplicate_drops += metrics.routing.duplicates_dropped;
  }
  assert(duplicate_drops != 0U);
  assert(session.stats().network.frames_dropped == 0U);
  for (std::size_t device = 0U; device < config.device_count; ++device)
    assert(session.set_device_network_online(device, false));
  assert(session.run_until(340U) == RuntimeSessionStatus::Ok);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  TemperatureSample sample{};
  for (std::size_t device = 0U; device < config.device_count; ++device)
    while (session.take_sample(device, &sample)) {}
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == config.device_count);
}

void test_three_real_cores_route_on_chain() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.topology = RuntimeTopologyKind::Chain;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.network_latency_ns = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 40U;
  config.route_lease_ns = 100U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);
  std::uint64_t count = 0U;
  assert(session.identity_neighbor_count(0U, &count) == UIM_OK && count == 1U);
  assert(session.identity_neighbor_count(1U, &count) == UIM_OK && count == 2U);
  assert(session.identity_neighbor_count(2U, &count) == UIM_OK && count == 1U);

  constexpr char first[] = "discovered-path";
  assert(session.send_message(0U, 2U, 71U, first, sizeof(first) - 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(50U) == RuntimeSessionStatus::Ok);
  receive(session, 71U, first);
  assert(session.run_until(80U) == RuntimeSessionStatus::Ok);

  constexpr char second[] = "cached-route";
  assert(session.send_message(0U, 2U, 72U, second, sizeof(second) - 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(120U) == RuntimeSessionStatus::Ok);
  receive(session, 72U, second);
  assert(session.run_until(122U) == RuntimeSessionStatus::Ok);
  assert(session.stats().network.frames_delivered >= 4U);
  RuntimeHostMetrics origin_metrics{};
  assert(session.device_metrics(0U, &origin_metrics));
  assert(origin_metrics.routing.route_count == 1U);
  assert(origin_metrics.routing.pending_count == 0U);
  assert(origin_metrics.routing.route_hits >= 1U);
  assert(session.set_device_network_online(1U, false));
  assert(session.run_until(180U) == RuntimeSessionStatus::Ok);
  assert(session.identity_neighbor_count(0U, &count) == UIM_OK && count == 0U);
  assert(session.set_device_network_online(1U, true));
  assert(session.run_until(182U) == RuntimeSessionStatus::Ok);
  assert(session.identity_neighbor_count(0U, &count) == UIM_OK && count == 1U);
  assert(session.identity_neighbor_count(1U, &count) == UIM_OK && count == 2U);
  constexpr char after_rejoin[] = "rediscovered-after-rejoin";
  assert(session.send_message(0U, 2U, 73U, after_rejoin,
      sizeof(after_rejoin) - 1U) == RuntimeSessionStatus::Ok);
  assert(session.run_until(280U) == RuntimeSessionStatus::Ok);
  receive(session, 73U, after_rejoin);
  assert(session.run_until(282U) == RuntimeSessionStatus::Ok);
  assert(session.device_metrics(0U, &origin_metrics));
  assert(origin_metrics.routing.discovery_started >= 2U);
  assert(origin_metrics.routing.route_count == 1U);
  assert(origin_metrics.routing.pending_count == 0U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  TemperatureSample sample{};
  for (std::size_t device = 0U; device < 3U; ++device)
    while (session.take_sample(device, &sample)) {}
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 3U);
}

void test_ring_discovery_suppresses_duplicate_delivery() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 4U;
  config.topology = RuntimeTopologyKind::Ring;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.network_latency_ns = 20U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 100U;
  config.route_pending_timeout_ns = 200U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);

  constexpr char payload[] = "ring-single-delivery";
  assert(session.send_message(0U, 2U, 82U, payload,
      sizeof(payload) - 1U) == RuntimeSessionStatus::Ok);
  assert(session.run_until(250U) == RuntimeSessionStatus::Ok);
  receive(session, 82U, payload);
  assert(session.run_until(500U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 64U> output{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(2U, &view, output.data(),
      output.size(), &required) == UIM_CORE_RUNTIME_ERR_EMPTY);

  std::uint64_t duplicate_drops = 0U;
  for (std::size_t device = 0U; device < config.device_count; ++device) {
    RuntimeHostMetrics metrics{};
    assert(session.device_metrics(device, &metrics));
    duplicate_drops += metrics.routing.duplicates_dropped;
  }
  assert(duplicate_drops != 0U);
  for (std::size_t device = 0U; device < config.device_count; ++device)
    assert(session.set_device_network_online(device, false));
  assert(session.run_until(540U) == RuntimeSessionStatus::Ok);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  TemperatureSample sample{};
  for (std::size_t device = 0U; device < config.device_count; ++device)
    while (session.take_sample(device, &sample)) {}
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == config.device_count);
}

void test_ttl_stops_flood_before_destination() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.topology = RuntimeTopologyKind::Chain;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.route_max_hops = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 40U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);
  assert(session.send_message(0U, 2U, 81U, "ttl", 3U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(42U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 8U> payload{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(2U, &view, payload.data(),
      payload.size(), &required) == UIM_CORE_RUNTIME_ERR_EMPTY);
  RuntimeHostMetrics relay_metrics{};
  assert(session.device_metrics(1U, &relay_metrics));
  assert(relay_metrics.routing.ttl_dropped >= 1U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  TemperatureSample sample{};
  for (std::size_t device = 0U; device < 3U; ++device)
    while (session.take_sample(device, &sample)) {}
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_routing_requires_identity_and_transport() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.routing_enabled = true;
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
  config.network_enabled = true;
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
}

void test_route_discovery_capacity_backpressures_sends() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.topology = RuntimeTopologyKind::Chain;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.route_discovery_capacity_per_core = 1U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 40U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);
  assert(session.send_message(0U, 2U, 91U, "a", 1U) ==
         RuntimeSessionStatus::Ok);
  RuntimeHostMetrics in_flight_metrics{};
  assert(session.device_metrics(0U, &in_flight_metrics));
  assert(in_flight_metrics.routing.discovery_count == 1U);
  assert(session.send_message(0U, 2U, 92U, "b", 1U) ==
         RuntimeSessionStatus::Capacity);
  assert(session.run_until(52U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 8U> payload{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(2U, &view, payload.data(),
      payload.size(), &required) == UIM_OK);
  assert(view.message_type == 91U && required == 1U && payload[0] == 'a');
  assert(session.receive_authenticated_message(2U, &view, payload.data(),
      payload.size(), &required) == UIM_CORE_RUNTIME_ERR_EMPTY);
  RuntimeHostMetrics origin_metrics{};
  assert(session.device_metrics(0U, &origin_metrics));
  assert(origin_metrics.routing.capacity_dropped >= 1U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_pending_route_keeps_stop_recoverable() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.topology = RuntimeTopologyKind::Chain;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 30U;
  config.route_pending_timeout_ns = 20U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.set_link(0U, 1U, false));
  assert(session.set_link(1U, 0U, false));
  assert(session.run_until(40U) == RuntimeSessionStatus::Ok);
  assert(session.send_message(0U, 1U, 93U, "pending", 7U) ==
         RuntimeSessionStatus::Ok);
  RuntimeHostMetrics metrics{};
  assert(session.device_metrics(0U, &metrics));
  assert(metrics.routing.pending_count != 0U);
  assert(session.request_stop() == RuntimeSessionStatus::Busy);
  assert(session.run_until(70U) == RuntimeSessionStatus::Ok);
  assert(session.device_metrics(0U, &metrics));
  assert(metrics.routing.pending_count == 0U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  TemperatureSample sample{};
  while (session.take_sample(0U, &sample)) {}
  while (session.take_sample(1U, &sample)) {}
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_grid_100_89_to_99_authenticated_send_at_t220() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 100U;
  config.topology = RuntimeTopologyKind::Grid;
  config.grid_columns = 10U;
  config.period_ns = 100000U;
  config.sample_capacity_per_device = 2U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.network_latency_ns = 1U;
  config.network_packet_capacity = 752U;
  config.identity_hello_interval_ns = 100U;
  config.identity_neighbor_lease_ns = 1000U;
  config.route_lease_ns = 5000U;
  config.route_pending_timeout_ns = 5000U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(220U) == RuntimeSessionStatus::Ok);
  std::uint64_t neighbors_89 = 0U;
  std::uint64_t neighbors_99 = 0U;
  assert(session.identity_neighbor_count(89U, &neighbors_89) == UIM_OK);
  assert(session.identity_neighbor_count(99U, &neighbors_99) == UIM_OK);
  assert(neighbors_89 == 3U && neighbors_99 == 2U);
  const auto has_current_peer = [&session](std::size_t device,
                                           std::uint64_t address) {
    std::uint64_t count = 0U;
    if (session.identity_neighbor_count(device, &count) != UIM_OK) return false;
    for (std::uint64_t index = 0U; index < count; ++index) {
      uim_core_identity_neighbor_v1_t neighbor{};
      neighbor.struct_size = sizeof(neighbor);
      neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
      if (session.identity_neighbor_at(device, index, &neighbor) == UIM_OK &&
          neighbor.transport_address == address &&
          neighbor.expires_at_ns > 220U &&
          neighbor.session_generation == 1U &&
          neighbor.last_message_sequence != 0U)
        return true;
    }
    return false;
  };
  constexpr std::uint64_t address_base = UINT64_C(0x100000000);
  assert(has_current_peer(89U, address_base + 99U));
  assert(has_current_peer(99U, address_base + 89U));
  const std::uint64_t accepted_before = session.stats().network.frames_accepted;
  constexpr char payload[] = "89-to-99-grid-authenticated-send";
  assert(session.send_message(89U, 99U, 901U, payload,
      sizeof(payload) - 1U) == RuntimeSessionStatus::Ok);
  assert(session.stats().network.frames_accepted > accepted_before);
  assert(session.run_until(240U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 64U> output{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  const auto receive_status = session.receive_authenticated_message(
      99U, &view, output.data(), output.size(), &required);
  assert(receive_status == UIM_OK);
  assert(view.message_type == 901U && required == sizeof(payload) - 1U);
  assert(std::memcmp(output.data(), payload, required) == 0);
  assert(session.stats().network.frames_dropped == 0U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  TemperatureSample sample{};
  for (std::size_t device = 0U; device < config.device_count; ++device)
    while (session.take_sample(device, &sample)) {}
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == config.device_count);
}
} // namespace

int main() {
  test_grid_100_89_to_99_authenticated_send_at_t220();
  test_grid_discovery_drops_returned_origin_frame();
  test_three_real_cores_route_on_chain();
  test_ring_discovery_suppresses_duplicate_delivery();
  test_ttl_stops_flood_before_destination();
  test_route_discovery_capacity_backpressures_sends();
  test_pending_route_keeps_stop_recoverable();
  test_routing_requires_identity_and_transport();
  return 0;
}
