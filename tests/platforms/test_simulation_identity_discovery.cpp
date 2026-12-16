#include "runtime_session.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

namespace {
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::SimulationRuntimeSession;

void initialize(RuntimeSessionConfig *config) {
  *config = RuntimeSessionConfig{};
  config->device_count = 2U;
  config->period_ns = 100U;
  config->network_enabled = true;
  config->identity_enabled = true;
  config->network_latency_ns = 2U;
  config->identity_hello_interval_ns = 10U;
  config->identity_neighbor_lease_ns = 25U;
}

std::uint64_t neighbors(SimulationRuntimeSession &session, std::size_t device) {
  std::uint64_t count = UINT64_MAX;
  assert(session.identity_neighbor_count(device, &count) == UIM_OK);
  return count;
}

void test_discovery_authentication_expiry_and_reconnect() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  initialize(&config);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.set_link(0U, 1U, false));
  assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 1U);
  assert(neighbors(session, 1U) == 0U);
  assert(session.send_message(1U, 0U, 16U, "x", 1U) ==
         RuntimeSessionStatus::NotNeighbor);

  assert(session.set_link(0U, 1U, true));
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 1U);
  assert(neighbors(session, 1U) == 1U);

  constexpr char payload[] = "device-local authenticated data";
  assert(session.send_message(0U, 1U, 17U, payload, sizeof(payload) - 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(14U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 64U> bytes{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(1U, &view, bytes.data(),
                                                bytes.size(), &required) == UIM_OK);
  assert(view.message_type == 17U && required == sizeof(payload) - 1U);
  assert(std::memcmp(bytes.data(), payload, sizeof(payload) - 1U) == 0);
  uim_core_identity_neighbor_v1_t neighbor{};
  neighbor.struct_size = sizeof(neighbor);
  neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  assert(session.identity_neighbor_at(1U, 0U, &neighbor) == UIM_OK);
  assert(std::memcmp(view.source_device_id, neighbor.device_id,
                     UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0);

  assert(session.set_link(0U, 1U, false));
  assert(session.set_link(1U, 0U, false));
  assert(session.run_until(40U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 0U);
  assert(neighbors(session, 1U) == 0U);
  assert(session.set_link(0U, 1U, true));
  assert(session.set_link(1U, 0U, true));
  assert(session.run_until(52U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 1U);
  assert(neighbors(session, 1U) == 1U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 2U);
}

void test_duplicate_signed_hello_and_message_are_rejected() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  initialize(&config);
  config.network_duplicate_every_n = 1U;
  config.network_packet_capacity = 8U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 1U && neighbors(session, 1U) == 1U);
  assert(session.send_message(0U, 1U, 19U, "x", 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(4U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 8U> bytes{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(1U, &view, bytes.data(),
                                                bytes.size(), &required) == UIM_OK);
  assert(required == 1U && bytes[0] == static_cast<unsigned char>('x'));
  assert(session.receive_authenticated_message(1U, &view, bytes.data(),
                                                bytes.size(), &required) ==
         UIM_CORE_RUNTIME_ERR_EMPTY);
  assert(session.stats().network.duplicate_copies >= 2U);
  assert(session.stats().network.frames_dropped >= 2U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_identity_requires_network_and_bounded_lease() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  initialize(&config);
  config.network_enabled = false;
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
  config.network_enabled = true;
  config.identity_neighbor_lease_ns = config.identity_hello_interval_ns - 1U;
  assert(session.open(config) == RuntimeSessionStatus::InvalidArgument);
}
} // namespace

int main() {
  test_discovery_authentication_expiry_and_reconnect();
  test_duplicate_signed_hello_and_message_are_rejected();
  test_identity_requires_network_and_bounded_lease();
  return 0;
}
