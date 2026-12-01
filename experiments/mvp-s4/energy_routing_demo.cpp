#include "energy_router.hpp"
#include "../mvp-s3/mesh.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct Result {
  std::uint64_t delivered = 0;
  std::uint64_t tx = 0;
  std::uint64_t rx = 0;
  std::uint64_t dropped_energy = 0;
  std::uint64_t consumed_uj = 0;
  std::uint64_t remaining_uj = 0;
  std::uint64_t relay2_remaining_uj = 0;
  std::uint64_t relay3_remaining_uj = 0;
  std::uint64_t route_changes = 0;
  std::vector<std::uint64_t> last_path;
};

uim_energy::Config config(std::uint64_t initial) {
  uim_energy::Config value;
  value.initial_uj = initial;
  value.idle_uw = 0;
  value.sleep_uw = 0;
  return value;
}

Result run(bool energy_aware) {
  uim_s3::Mesh mesh({4, 3, config(100000)});
  for (std::uint64_t id = 1; id <= 4; ++id) {
    const auto initial = id == 2 ? 900 : (id == 3 ? 100000 : 100000);
    if (mesh.add_node(id, {{0, 25000}, {1, 25100}}, config(initial)) !=
        uim_s3::Status::OK)
      throw std::runtime_error("add node");
  }
  for (const auto& edge : {std::pair<std::uint64_t, std::uint64_t>{1, 2},
                           {2, 4}, {1, 3}, {3, 4}})
    if (mesh.set_link(edge.first, edge.second, true, 0) != uim_s3::Status::OK)
      throw std::runtime_error("set link");
  if (mesh.advertise_route(2, 4, {2, 4}, 200, 1000, 1000, 0) !=
          uim_s3::Status::OK ||
      mesh.advertise_route(3, 4, {3, 4}, 200, 1000, 1000, 0) !=
          uim_s3::Status::OK)
    throw std::runtime_error("route advertisement");
  if (mesh.run_until(1) != uim_s3::Status::OK)
    throw std::runtime_error("neighbor discovery");

  uim_s4::EnergyRouteConfig policy_config;
  policy_config.low_energy_threshold_uj = 2000;
  policy_config.low_energy_penalty = 5000000;
  policy_config.forward_energy_cost_weight = 1000;
  uim_s4::EnergyRouter router(policy_config);
  std::vector<std::uint64_t> shortest_path{1, 2, 4};
  Result result;
  constexpr std::uint64_t attempts = 20;
  for (std::uint64_t i = 0; i < attempts; ++i) {
    const auto at = 2 + i * 20;
    if (energy_aware) {
      std::vector<uim_s4::RouteCandidate> local_ads;
      for (const auto& ad : mesh.route_advertisements(1, 4, at))
        local_ads.push_back({ad.neighbor_id, ad.remaining_energy_uj,
                             ad.expected_forward_energy_uj,
                             ad.link_quality_per_mille, ad.path, true, false,
                             ad.expires_at_ns});
      auto decision = router.choose(1, 4, 99900 - i * 125,
                                    local_ads, at);
      if (!decision.found)
        throw std::runtime_error("no energy route");
      result.last_path = std::move(decision.path);
    } else {
      result.last_path = shortest_path;
    }
    if (mesh.send_routed_sample(1, 4, result.last_path, at) !=
        uim_s3::Status::OK)
      throw std::runtime_error("send routed sample");
    if (mesh.run_until(at + 10) != uim_s3::Status::OK)
      throw std::runtime_error("route delivery run");
  }
  const auto total = mesh.energy_totals();
  const auto stats = mesh.stats();
  result.delivered = mesh.deliveries(4).size();
  result.tx = stats.tx;
  result.rx = stats.rx;
  result.dropped_energy = stats.drop_energy;
  result.consumed_uj = total.consumed_uj();
  result.remaining_uj = total.remaining_uj;
  result.relay2_remaining_uj = mesh.energy(2).remaining_uj;
  result.relay3_remaining_uj = mesh.energy(3).remaining_uj;
  result.route_changes = router.route_changes();
  return result;
}

bool same(const Result& a, const Result& b) {
  return a.delivered == b.delivered && a.tx == b.tx && a.rx == b.rx &&
         a.dropped_energy == b.dropped_energy &&
         a.consumed_uj == b.consumed_uj &&
         a.remaining_uj == b.remaining_uj &&
         a.relay2_remaining_uj == b.relay2_remaining_uj &&
         a.relay3_remaining_uj == b.relay3_remaining_uj &&
         a.route_changes == b.route_changes && a.last_path == b.last_path;
}

void print(const Result& result) {
  std::cout << "{";
  std::cout << "\"delivered\":" << result.delivered
            << ",\"tx\":" << result.tx << ",\"rx\":" << result.rx
            << ",\"drop_energy\":" << result.dropped_energy
            << ",\"energy_consumed_uj\":" << result.consumed_uj
            << ",\"energy_remaining_uj\":" << result.remaining_uj
            << ",\"relay2_remaining_uj\":" << result.relay2_remaining_uj
            << ",\"relay3_remaining_uj\":" << result.relay3_remaining_uj
            << ",\"route_changes\":" << result.route_changes
            << ",\"last_path\":[";
  for (std::size_t i = 0; i < result.last_path.size(); ++i) {
    if (i) std::cout << ',';
    std::cout << result.last_path[i];
  }
  std::cout << "]}";
}
}  // namespace

int main() {
  try {
    const auto shortest = run(false);
    const auto shortest_replay = run(false);
    const auto aware = run(true);
    const auto aware_replay = run(true);
    if (!same(shortest, shortest_replay) || !same(aware, aware_replay) ||
        !shortest.delivered || shortest.delivered >= 20 ||
        aware.delivered != 20 ||
        aware.last_path != std::vector<std::uint64_t>{1, 3, 4})
      return 1;
    const auto per_delivery_shortest = shortest.consumed_uj / shortest.delivered;
    const auto per_delivery_aware = aware.consumed_uj / aware.delivered;
    const auto saved_per_delivery = per_delivery_shortest > per_delivery_aware
        ? (per_delivery_shortest - per_delivery_aware) * 100 /
              per_delivery_shortest
        : 0;
    std::cout << "{\"attempts\":20,\"deterministic_replay\":true,\"shortest_path_baseline\":";
    print(shortest);
    std::cout << ",\"energy_aware\":";
    print(aware);
    std::cout << ",\"energy_per_delivery_uj\":{\"shortest\":"
              << per_delivery_shortest << ",\"energy_aware\":"
              << per_delivery_aware << "},\"per_delivery_energy_reduction_percent\":"
              << saved_per_delivery << "}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
