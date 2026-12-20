#include "collaboration.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <string_view>
#include <thread>

namespace {
using namespace uim::platforms::simulation;
using namespace uim::simulator::apps;
using nlohmann::json;

volatile std::sig_atomic_t stopping = 0;
void on_stop(int) { stopping = 1; }

json inspect(const SimulationRuntimeSession &session, std::size_t i,
             const std::string &id) {
  json device{{"index", i}, {"id", id}};
  bool flag = false;
  if (session.device_network_online(i, &flag)) device["online"] = flag;
  if (session.device_sleeping(i, &flag)) device["sleeping"] = flag;
  RuntimeHostMetrics metrics{};
  if (session.device_metrics(i, &metrics)) {
    device["metrics"] = {
        {"provider_requests", metrics.provider_requests},
        {"provider_responses", metrics.provider_responses},
        {"core_allocator_current_bytes", metrics.core_allocator_current_bytes},
        {"core_allocator_peak_bytes", metrics.core_allocator_peak_bytes}};
  }
  RuntimeVirtualEnergyMetrics energy{};
  if (session.device_virtual_energy(i, &energy)) {
    device["energy"] = {{"tx_uj", energy.tx_uj}, {"rx_uj", energy.rx_uj},
                        {"idle_uj", energy.idle_uj}, {"sleep_uj", energy.sleep_uj},
                        {"compute_uj", energy.compute_uj}};
  }
  std::uint64_t count = 0;
  if (session.capability_count(i, &count) == UIM_OK) {
    auto &names = device["capabilities"] = json::array();
    auto &providers = device["providers"] = json::array();
    for (std::uint64_t j = 0; j < count; ++j) {
      uim_capability_id_v1_t key{};
      uim_capability_view_v1_t view{};
      view.struct_size = sizeof(view);
      view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
      if (session.capability_at(i, j, &key, &view) != UIM_OK) {
        names = providers = nullptr;
        break;
      }
      names.push_back(capability_name(view.capability_kind));
      providers.push_back(std::to_string(view.logical_provider_id));
    }
  }
  if (session.identity_neighbor_count(i, &count) == UIM_OK) {
    auto &neighbors = device["neighbors"] = json::array();
    for (std::uint64_t j = 0; j < count; ++j) {
      uim_core_identity_neighbor_v1_t peer{};
      peer.struct_size = sizeof(peer);
      peer.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
      if (session.identity_neighbor_at(i, j, &peer) != UIM_OK) {
        neighbors = nullptr;
        break;
      }
      neighbors.push_back(std::to_string(peer.transport_address));
    }
  }
  return device;
}

bool snapshot(const SimulationRuntimeSession &session, const ScenarioConfig &config) {
  if (stopping) return false;
  json devices = json::array(), links = json::array();
  for (std::size_t i = 0; i < config.device_ids.size(); ++i) {
    devices.push_back(inspect(session, i, config.device_ids[i]));
    std::size_t count = 0;
    if (!session.network_direct_peer_count(i, &count)) {
      links = nullptr;
      continue;
    }
    // Scenario links are bidirectional. Report each active pair once.
    for (std::size_t j = 0; !links.is_null() && j < count; ++j) {
      std::size_t peer = 0;
      if (!session.network_direct_peer_at(i, j, &peer)) links = nullptr;
      else if (i < peer) links.push_back({i, peer});
    }
  }
  json frame{{"type", "snapshot"}, {"time_ns", session.now_ns()},
             {"devices", std::move(devices)}, {"links", std::move(links)}};
  std::puts(frame.dump().c_str());
  // Bound presentation delay even for scenarios with thousands of events.
  static unsigned paced_frames = 0;
  if (paced_frames++ < 16)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  return !stopping;
}
} // namespace

int main(int argc, char **argv) {
  if (argc != 3) return 2;
  const std::string_view command(argv[1]);
  if (command == "--validate") {
    ScenarioConfig config;
    std::string error;
    if (!load_scenario_file(argv[2], &config, &error)) {
      std::fprintf(stderr, "%s\n", error.c_str());
      return 2;
    }
    std::puts("{\"type\":\"validated\",\"time_ns\":0}");
    return 0;
  }
  if (command != "--scenario") return 2;
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  std::signal(SIGTERM, on_stop);
  std::signal(SIGINT, on_stop);
  return run_collaboration(argc, argv, snapshot);
}
