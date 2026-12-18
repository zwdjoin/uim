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

void test_dynamic_network_membership_drops_stale_frames_and_recovers() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  initialize(&config);
  config.network_latency_ns = 2U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 1U && neighbors(session, 1U) == 1U);

  /* A frame already in flight must not cross after its peer leaves. */
  assert(session.send_message(0U, 1U, 23U, "stale", 5U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(12U) == RuntimeSessionStatus::Ok);
  assert(session.set_device_network_online(1U, false));
  bool online = true;
  assert(session.device_network_online(1U, &online) && !online);
  assert(session.send_message(1U, 0U, 26U, "offline-source", 14U) ==
         RuntimeSessionStatus::NotNeighbor);
  assert(session.send_message(0U, 1U, 27U, "offline-target", 14U) ==
         RuntimeSessionStatus::NotNeighbor);
  std::size_t peers = 99U;
  assert(session.network_direct_peer_count(0U, &peers) && peers == 0U);
  assert(session.run_until(13U) == RuntimeSessionStatus::Ok);
  assert(session.set_device_network_online(1U, true));
  assert(session.run_until(14U) == RuntimeSessionStatus::Ok);
  assert(session.stats().network.frames_dropped == 1U);
  std::array<unsigned char, 16U> payload{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(1U, &view, payload.data(),
      payload.size(), &required) != UIM_OK);

  /* The source's old in-flight frames are fenced across its own rejoin too. */
  assert(session.send_message(0U, 1U, 28U, "source-stale", 12U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(14U) == RuntimeSessionStatus::Ok);
  assert(session.set_device_network_online(0U, false));
  assert(session.run_until(15U) == RuntimeSessionStatus::Ok);
  assert(session.set_device_network_online(0U, true));
  assert(session.run_until(16U) == RuntimeSessionStatus::Ok);
  /* Rejoin sends authenticated Hellos from both live neighbors. Any Hello
     crossing the membership-generation boundary is also correctly counted
     as a dropped stale frame, so assert the two injected stale data frames
     remain visible without assuming there are no control frames in flight. */
  assert(session.stats().network.frames_dropped >= 2U);
  assert(session.receive_authenticated_message(1U, &view, payload.data(),
      payload.size(), &required) != UIM_OK);

  /* Neighbor state ages out while absent; Core instances remain live. */
  assert(session.set_device_network_online(1U, false));
  assert(session.run_until(42U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 0U && neighbors(session, 1U) == 0U);
  assert(session.stats().cores_started == 2U);
  assert(session.set_device_network_online(1U, true));
  assert(session.device_network_online(1U, &online) && online);
  assert(session.run_until(52U) == RuntimeSessionStatus::Ok);
  assert(neighbors(session, 0U) == 1U && neighbors(session, 1U) == 1U);
  assert(session.send_message(0U, 1U, 24U, "fresh", 5U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(54U) == RuntimeSessionStatus::Ok);
  assert(session.receive_authenticated_message(1U, &view, payload.data(),
      payload.size(), &required) == UIM_OK);
  assert(view.message_type == 24U && required == 5U &&
         std::memcmp(payload.data(), "fresh", 5U) == 0);
  assert(session.send_message(1U, 0U, 25U, "stale-outbox", 12U) ==
         RuntimeSessionStatus::Ok);
  assert(session.set_device_network_online(1U, false));
  assert(session.run_until(56U) == RuntimeSessionStatus::Ok);
  assert(session.stats().network.frames_dropped >= 2U);
  assert(session.receive_authenticated_message(0U, &view, payload.data(),
      payload.size(), &required) != UIM_OK);
  assert(session.set_device_network_online(1U, true));
  assert(session.run_until(64U) == RuntimeSessionStatus::Ok);
  assert(session.receive_authenticated_message(0U, &view, payload.data(),
      payload.size(), &required) != UIM_OK);
  assert(session.stats().cores_started == 2U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(!session.set_device_network_online(1U, false));
  assert(!session.set_link(0U, 1U, false));
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 2U);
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
  test_dynamic_network_membership_drops_stale_frames_and_recovers();
  test_identity_requires_network_and_bounded_lease();
  return 0;
}
