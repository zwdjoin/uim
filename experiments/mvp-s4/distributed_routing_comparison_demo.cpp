#include "../mvp-s3/mesh.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {
struct Result {
  std::uint64_t delivered = 0;
  std::uint64_t tx = 0;
  std::uint64_t rx = 0;
  std::uint64_t forwarded = 0;
  std::uint64_t control_tx = 0;
  std::uint64_t control_rx = 0;
  std::uint64_t drop_energy = 0;
  std::uint64_t initial_uj = 0;
  std::uint64_t remaining_uj = 0;
  std::uint64_t route_changes = 0;
  std::uint64_t first_depletion_observed_ns = 0;
  std::uint64_t first_hop = 0;
  std::vector<uim_s3::Delivery> deliveries;
  std::vector<uim_s3::LearnedRoute> routes;
  std::vector<uim_s3::EnergyTotals> per_device;
};

Result run(uim_s3::RoutePolicy policy, std::uint64_t weak_relay_energy) {
  uim_s3::Mesh::Config config{100, 2};
  config.routing.policy = policy;
  config.routing.low_energy_threshold_uj = 10000;
  config.routing.low_energy_penalty = 10000000;
  config.routing.forward_energy_weight = 1000;
  config.routing.route_lease_ns = 100000;
  uim_s3::Mesh mesh(config);
  for (std::uint64_t id = 1; id <= 100; ++id) {
    uim_energy::Config energy;
    energy.initial_uj = id == 2 ? weak_relay_energy : 100000;
    energy.idle_uw = 0;
    energy.sleep_uw = 0;
    if (mesh.add_node(id, {{0, 25000}, {1000, 25100}}, energy) !=
        uim_s3::Status::OK)
      throw std::runtime_error("add node");
  }
  for (std::uint64_t id = 1; id < 100; ++id)
    if (mesh.set_link(id, id + 1, true, 0) != uim_s3::Status::OK)
      throw std::runtime_error("set chain link");
  if (mesh.set_link(1, 100, true, 0) != uim_s3::Status::OK ||
      mesh.discover_route(1, 51, 50, 1) != uim_s3::Status::OK ||
      mesh.run_until(250) != uim_s3::Status::OK)
    throw std::runtime_error("discover ring paths");

  Result result;
  result.routes = mesh.routes(1, 51, 250);
  if (result.routes.size() != 2 || result.routes[0].hops != 50 ||
      result.routes[1].hops != 50)
    throw std::runtime_error("two equal-hop paths not discovered");
  constexpr std::uint64_t attempts = 100;
  for (std::uint64_t index = 0; index < attempts; ++index) {
    const auto at = 251 + index * 200;
    if (mesh.send_autonomous_sample(1, 51, 50, at) != uim_s3::Status::OK)
      throw std::runtime_error("send fixed-load sample");
    if (mesh.run_until(at + 110) != uim_s3::Status::OK)
      throw std::runtime_error("run fixed-load sample");
    if (!result.first_depletion_observed_ns) {
      for (std::uint64_t id = 1; id <= 100; ++id)
        if (mesh.energy(id).remaining_uj == 0) {
          result.first_depletion_observed_ns = at + 110;
          break;
        }
    }
  }
  result.deliveries = mesh.deliveries(51);
  result.delivered = result.deliveries.size();
  const auto stats = mesh.stats();
  result.tx = stats.tx;
  result.rx = stats.rx;
  result.forwarded = stats.forwarded;
  result.control_tx = stats.control_tx;
  result.control_rx = stats.control_rx;
  result.drop_energy = stats.drop_energy;
  result.route_changes = stats.route_switches;
  result.first_hop = mesh.selected_next_hop(1, 51);
  const auto totals = mesh.energy_totals();
  result.initial_uj = totals.initial_uj;
  result.remaining_uj = totals.remaining_uj;
  result.per_device.reserve(100);
  for (std::uint64_t id = 1; id <= 100; ++id)
    result.per_device.push_back(mesh.energy(id));
  return result;
}

bool same(const Result& a, const Result& b) {
  if (a.delivered != b.delivered || a.tx != b.tx || a.rx != b.rx ||
      a.forwarded != b.forwarded || a.control_tx != b.control_tx ||
      a.control_rx != b.control_rx || a.drop_energy != b.drop_energy ||
      a.initial_uj != b.initial_uj || a.remaining_uj != b.remaining_uj ||
      a.first_hop != b.first_hop || a.route_changes != b.route_changes ||
      a.first_depletion_observed_ns != b.first_depletion_observed_ns ||
      a.deliveries.size() != b.deliveries.size() ||
      a.routes.size() != b.routes.size() ||
      a.per_device.size() != b.per_device.size())
    return false;
  for (std::size_t i = 0; i < a.deliveries.size(); ++i) {
    const auto& x = a.deliveries[i];
    const auto& y = b.deliveries[i];
    if (std::tie(x.origin, x.destination, x.sequence, x.time_ns) !=
        std::tie(y.origin, y.destination, y.sequence, y.time_ns))
      return false;
  }
  for (std::size_t i = 0; i < a.per_device.size(); ++i)
    if (a.per_device[i].remaining_uj != b.per_device[i].remaining_uj ||
        a.per_device[i].consumed_uj() != b.per_device[i].consumed_uj())
      return false;
  for (std::size_t i = 0; i < a.routes.size(); ++i)
    if (a.routes[i].path != b.routes[i].path ||
        a.routes[i].sequence != b.routes[i].sequence)
      return false;
  return true;
}

std::uint64_t consumed(const Result& result) {
  return result.initial_uj - result.remaining_uj;
}

void print(const Result& result) {
  const auto per_success = result.delivered
                               ? consumed(result) / result.delivered
                               : 0;
  std::cout << "{\"attempts\":100,\"delivered\":" << result.delivered
            << ",\"delivery_rate_percent\":" << result.delivered
            << ",\"tx\":" << result.tx << ",\"rx\":" << result.rx
            << ",\"forwarded\":" << result.forwarded
            << ",\"control_tx\":" << result.control_tx
            << ",\"control_rx\":" << result.control_rx
            << ",\"drop_energy\":" << result.drop_energy
            << ",\"initial_uj\":" << result.initial_uj
            << ",\"consumed_uj\":" << consumed(result)
            << ",\"remaining_uj\":" << result.remaining_uj
            << ",\"energy_per_success_uj\":" << per_success
            << ",\"node2_remaining_uj\":"
            << result.per_device.at(1).remaining_uj
            << ",\"node100_remaining_uj\":"
            << result.per_device.at(99).remaining_uj
            << ",\"first_depletion_observed_ns\":"
            << result.first_depletion_observed_ns
            << ",\"first_hop\":" << result.first_hop
            << ",\"route_changes\":" << result.route_changes << "}";
}
}  // namespace

int main() {
  try {
    const auto shortest = run(uim_s3::RoutePolicy::SHORTEST, 2000);
    const auto aware = run(uim_s3::RoutePolicy::ENERGY_AWARE, 2000);
    const auto shortest_replay = run(uim_s3::RoutePolicy::SHORTEST, 2000);
    const auto aware_replay = run(uim_s3::RoutePolicy::ENERGY_AWARE, 2000);
    const auto high_energy_shortest =
        run(uim_s3::RoutePolicy::SHORTEST, 100000);
    const auto high_energy_aware =
        run(uim_s3::RoutePolicy::ENERGY_AWARE, 100000);
    if (!same(shortest, shortest_replay) || !same(aware, aware_replay) ||
        shortest.control_tx != aware.control_tx ||
        shortest.control_rx != aware.control_rx ||
        shortest.first_hop != 2 || aware.first_hop != 100 ||
        shortest.delivered >= aware.delivered ||
        high_energy_shortest.delivered != 100 ||
        high_energy_aware.delivered != 100)
      return 1;
    std::cout << "{\"topology\":\"100-node-ring\",\"scenario\":\"fixed-commands-v1\",\"discovery\":\"same-on-demand-path-vector\",\"messages\":100,\"send_interval_ns\":200,\"simulated_end_ns\":20161,\"deterministic_replay\":true,\"low_relay_energy_uj\":{\"shortest_path\":";
    print(shortest);
    std::cout << ",\"energy_aware\":";
    print(aware);
    std::cout << "},\"matched_high_energy_uj\":{\"shortest_path\":";
    print(high_energy_shortest);
    std::cout << ",\"energy_aware\":";
    print(high_energy_aware);
    std::cout << "}}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
