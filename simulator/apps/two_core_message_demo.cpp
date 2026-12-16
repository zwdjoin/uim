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
  config.network_latency_ns = 3U;
  if (session.open(config) != RuntimeSessionStatus::Ok)
    return 1;

  constexpr char payload[] = "hello from real Core 1";
  if (session.send_message(0U, 1U, 1U, payload, sizeof(payload) - 1U) !=
      RuntimeSessionStatus::Ok)
    return 2;
  if (session.run_until(3U) != RuntimeSessionStatus::Ok)
    return 3;

  std::array<unsigned char, 64U> received{};
  uim_core_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  std::uint64_t required = 0U;
  const uim_status_t status = session.receive_message(
      1U, &view, received.data(), received.size(), &required);
  const bool matched = status == UIM_OK && required == sizeof(payload) - 1U &&
      std::memcmp(received.data(), payload, sizeof(payload) - 1U) == 0 &&
      view.source_address == UINT64_C(0x100000000) &&
      view.destination_address == UINT64_C(0x100000001) &&
      view.message_type == 1U;
  const VirtualNetworkMetrics network = session.stats().network;
  if (!matched || network.frames_accepted != 1U ||
      network.frames_delivered != 1U || network.frames_pending != 0U)
    return 4;

  if (session.request_stop() != RuntimeSessionStatus::Ok ||
      session.close() != RuntimeSessionStatus::Ok)
    return 5;
  std::printf("{\"cores\":2,\"message_type\":%u,\"bytes\":%llu,"
              "\"virtual_latency_ns\":3,\"transport_accepted\":1,"
              "\"destination_inbox_accepted\":1,"
              "\"application_received\":true,\"closed\":true}\n",
              view.message_type, static_cast<unsigned long long>(required));
  return 0;
}
