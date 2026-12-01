#include "energy_router.hpp"
#include "../mvp-s3/mesh.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
struct Result {
  std::uint64_t delivered = 0;
  std::uint64_t tx = 0;
  std::uint64_t rx = 0;
  std::uint64_t drop_energy = 0;
  std::uint64_t drop_link = 0;
  std::uint64_t initial_uj = 0;
  std::uint64_t consumed_uj = 0;
  std::uint64_t remaining_uj = 0;
  std::uint64_t min_remaining_uj = 0;
  std::uint64_t first_energy_drop_ns = 0;
  std::uint64_t relay2_remaining_uj = 0;
  std::uint64_t relay100_remaining_uj = 0;
  std::uint64_t route_changes = 0;
  std::vector<uim_s3::Delivery> deliveries;
  std::vector<uim_s3::EnergyTotals> per_device;
  uim_s3::Stats stats{};
};

uim_energy::Config config(std::uint64_t initial) {
  uim_energy::Config value;
  value.initial_uj = initial;
  value.idle_uw = 0;
  value.sleep_uw = 0;
  return value;
}

std::vector<std::uint64_t> shortest_path() {
  std::vector<std::uint64_t> path;
  for (std::uint64_t id = 1; id <= 51; ++id) path.push_back(id);
  return path;
}

std::vector<std::uint64_t> reserve_path() {
  std::vector<std::uint64_t> path{1};
  for (std::uint64_t id = 100; id >= 51; --id) path.push_back(id);
  return path;
}

Result run(bool energy_aware) {
  uim_s3::Mesh mesh({100, 10, config(100000)});
  for (std::uint64_t id = 1; id <= 100; ++id) {
    const auto node_config = id == 2 ? config(2000) : config(100000);
    if (mesh.add_node(id, {{0, 25000}, {1, 25100}}, node_config) !=
        uim_s3::Status::OK)
      throw std::runtime_error("100-node add node");
  }
  for (std::uint64_t id = 1; id <= 100; ++id) {
    const auto next = id == 100 ? 1 : id + 1;
    if (mesh.set_link(id, next, true, 0) != uim_s3::Status::OK)
      throw std::runtime_error("100-node set ring link");
  }
  uim_s4::EnergyRouteConfig policy_config;
  policy_config.hop_cost = 1000000;
  policy_config.low_energy_threshold_uj = 5000;
  policy_config.low_energy_penalty = 10000000;
  policy_config.forward_energy_cost_weight = 100;
  uim_s4::EnergyRouter router(policy_config);
  const auto short_route = shortest_path();
  const auto high_reserve_route = reserve_path();
  const std::vector<std::uint64_t> short_ad(short_route.begin() + 1,
                                            short_route.end());
  const std::vector<std::uint64_t> reserve_ad(high_reserve_route.begin() + 1,
                                              high_reserve_route.end());
  if (mesh.advertise_route(2, 51, short_ad, 7500, 1000, 1000000, 0) !=
          uim_s3::Status::OK ||
      mesh.advertise_route(100, 51, reserve_ad, 7500, 1000, 1000000, 0) !=
          uim_s3::Status::OK ||
      mesh.run_until(1) != uim_s3::Status::OK)
    throw std::runtime_error("100-node local route advertisements");
  Result result;
  constexpr std::uint64_t attempts = 100;
  for (std::uint64_t i = 0; i < attempts; ++i) {
    const auto at = 2 + i * 1000;
    std::vector<std::uint64_t> path = short_route;
    if (energy_aware) {
      std::vector<uim_s4::RouteCandidate> local_ads;
      for (const auto& ad : mesh.route_advertisements(1, 51, at))
        local_ads.push_back({ad.neighbor_id, ad.remaining_energy_uj,
                             ad.expected_forward_energy_uj,
                             ad.link_quality_per_mille, ad.path, true, false,
                             ad.expires_at_ns});
      path = router.choose(1, 51, 99900 - i * 125, local_ads, at).path;
    }
    if (path.empty()) throw std::runtime_error("100-node route selection");
    if (mesh.send_routed_sample(1, 51, path, at) != uim_s3::Status::OK)
      throw std::runtime_error("100-node routed send");
    if (mesh.run_until(at + 200) != uim_s3::Status::OK)
      throw std::runtime_error("100-node route run");
    if (!result.first_energy_drop_ns && mesh.stats().drop_energy)
      result.first_energy_drop_ns = at;
  }
  result.deliveries = mesh.deliveries(51);
  result.stats = mesh.stats();
  result.tx = result.stats.tx;
  result.rx = result.stats.rx;
  result.drop_energy = result.stats.drop_energy;
  result.drop_link = result.stats.drop_link;
  const auto total = mesh.energy_totals();
  result.initial_uj = total.initial_uj;
  result.consumed_uj = total.consumed_uj();
  result.remaining_uj = total.remaining_uj;
  result.delivered = result.deliveries.size();
  result.min_remaining_uj = UINT64_MAX;
  result.per_device.reserve(100);
  for (std::uint64_t id = 1; id <= 100; ++id) {
    const auto energy = mesh.energy(id);
    result.per_device.push_back(energy);
    result.min_remaining_uj = std::min(result.min_remaining_uj,
                                       energy.remaining_uj);
  }
  result.relay2_remaining_uj = mesh.energy(2).remaining_uj;
  result.relay100_remaining_uj = mesh.energy(100).remaining_uj;
  result.route_changes = router.route_changes();
  return result;
}

bool same(const Result& a, const Result& b) {
  if (a.delivered != b.delivered || a.tx != b.tx || a.rx != b.rx ||
      a.drop_energy != b.drop_energy || a.drop_link != b.drop_link ||
      a.initial_uj != b.initial_uj || a.consumed_uj != b.consumed_uj ||
      a.remaining_uj != b.remaining_uj ||
      a.min_remaining_uj != b.min_remaining_uj ||
      a.first_energy_drop_ns != b.first_energy_drop_ns ||
      a.relay2_remaining_uj != b.relay2_remaining_uj ||
      a.relay100_remaining_uj != b.relay100_remaining_uj ||
      a.route_changes != b.route_changes ||
      a.deliveries.size() != b.deliveries.size() ||
      a.per_device.size() != b.per_device.size())
    return false;
  for (std::size_t i = 0; i < a.deliveries.size(); ++i) {
    const auto& x = a.deliveries[i];
    const auto& y = b.deliveries[i];
    if (x.origin != y.origin || x.destination != y.destination ||
        x.sequence != y.sequence || x.time_ns != y.time_ns ||
        x.temperature_mdegc != y.temperature_mdegc)
      return false;
  }
  for (std::size_t i = 0; i < a.per_device.size(); ++i) {
    if (a.per_device[i].remaining_uj != b.per_device[i].remaining_uj ||
        a.per_device[i].consumed_uj() != b.per_device[i].consumed_uj())
      return false;
  }
  return true;
}

void print(const Result& result) {
  std::cout << "{";
  std::cout << "\"nodes\":100,\"attempts\":100,\"delivered\":"
            << result.delivered << ",\"delivery_rate_percent\":"
            << (result.delivered * 100 / 100) << ",\"tx\":" << result.tx
            << ",\"rx\":" << result.rx << ",\"drop_energy\":"
            << result.drop_energy << ",\"drop_link\":" << result.drop_link
            << ",\"initial_uj\":" << result.initial_uj
            << ",\"consumed_uj\":" << result.consumed_uj
            << ",\"remaining_uj\":" << result.remaining_uj
            << ",\"min_remaining_uj\":" << result.min_remaining_uj
            << ",\"first_energy_drop_ns\":" << result.first_energy_drop_ns
            << ",\"relay2_remaining_uj\":" << result.relay2_remaining_uj
            << ",\"relay100_remaining_uj\":" << result.relay100_remaining_uj
            << ",\"route_changes\":" << result.route_changes
            << "}";
}
}  // namespace

int main() {
  try {
    const auto shortest = run(false);
    const auto shortest_replay = run(false);
    const auto aware = run(true);
    const auto aware_replay = run(true);
    if (!same(shortest, shortest_replay) || !same(aware, aware_replay) ||
        shortest.delivered >= aware.delivered || aware.delivered != 100 ||
        shortest.drop_link || aware.drop_link)
      return 1;
    std::cout << "{\"topology\":\"100-node-ring\",\"fixed_seed\":1,\"deterministic_replay\":true,\"shortest_path_baseline\":";
    print(shortest);
    std::cout << ",\"energy_aware\":";
    print(aware);
    std::cout << "}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
