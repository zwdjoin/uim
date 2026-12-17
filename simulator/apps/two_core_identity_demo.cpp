#include "runtime_session.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

int main() {
  using namespace uim::platforms::simulation;
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.network_latency_ns = 2U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 30U;
  if (session.open(config) != RuntimeSessionStatus::Ok ||
      session.run_until(2U) != RuntimeSessionStatus::Ok)
    return 1;

  std::uint64_t neighbors0 = 0U, neighbors1 = 0U;
  if (session.identity_neighbor_count(0U, &neighbors0) != UIM_OK ||
      session.identity_neighbor_count(1U, &neighbors1) != UIM_OK ||
      neighbors0 != 1U || neighbors1 != 1U)
    return 2;
  uim_core_identity_neighbor_v1_t neighbor{};
  neighbor.struct_size = sizeof(neighbor);
  neighbor.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  if (session.identity_neighbor_at(1U, 0U, &neighbor) != UIM_OK)
    return 3;

  constexpr char payload[] = "authenticated hello";
  if (session.send_message(0U, 1U, 7U, payload, sizeof(payload) - 1U) !=
          RuntimeSessionStatus::Ok ||
      session.run_until(4U) != RuntimeSessionStatus::Ok)
    return 4;
  std::array<unsigned char, 64U> received{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  const uim_status_t receive_status = session.receive_authenticated_message(
      1U, &view, received.data(), received.size(), &required);
  const bool matched = receive_status == UIM_OK &&
      view.message_type == 7U && required == sizeof(payload) - 1U &&
      std::memcmp(received.data(), payload, sizeof(payload) - 1U) == 0 &&
      std::memcmp(view.source_device_id, neighbor.device_id,
                  UIM_CORE_IDENTITY_DEVICE_ID_BYTES) == 0;
  const auto stats = session.stats();
  if (!matched || stats.cores_created != 2U ||
      stats.network.frames_delivered < 3U || stats.network.frames_pending != 0U)
    return 5;
  if (session.request_stop() != RuntimeSessionStatus::Ok ||
      session.close() != RuntimeSessionStatus::Ok)
    return 6;
  std::printf("{\"cores\":2,\"identity\":\"Ed25519\","
              "\"neighbors_each\":1,\"authenticated_message\":true,"
              "\"virtual_latency_ns\":2,\"closed\":true}\n");
  return 0;
}
