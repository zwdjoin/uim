#include "../mvp-s3/mesh.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {
struct Result {
  std::vector<uim_s3::LearnedRoute> routes;
  std::vector<uim_s3::Delivery> deliveries;
  uim_s3::Stats stats{};
  uim_s3::EnergyTotals energy{};
};

Result run() {
  uim_s3::Mesh mesh({100, 10});
  for (std::uint64_t id = 1; id <= 100; ++id)
    if (mesh.add_node(id, {{0, 25000}, {1000, 25100}}) !=
        uim_s3::Status::OK)
      throw std::runtime_error("add node");
  for (std::uint64_t id = 1; id < 100; ++id)
    if (mesh.set_link(id, id + 1, true, 0) != uim_s3::Status::OK)
      throw std::runtime_error("set link");

  if (mesh.routes(1, 100, 0).size() != 0 ||
      mesh.send_autonomous_sample(1, 100, 99, 1) != uim_s3::Status::OK ||
      mesh.run_until(700) != uim_s3::Status::OK)
    throw std::runtime_error("cold-start autonomous discovery and send");
  Result result;
  result.routes = mesh.routes(1, 100, 700);
  if (result.routes.empty() || result.routes.front().hops != 99)
    throw std::runtime_error("99-hop route missing");
  result.deliveries = mesh.deliveries(100);
  result.stats = mesh.stats();
  result.energy = mesh.energy_totals();
  if (result.deliveries.size() != 1 || result.stats.route_buffered != 1 ||
      result.stats.route_buffer_expired != 0 || result.stats.control_tx == 0 ||
      result.stats.control_rx == 0 || result.energy.consumed_uj() == 0)
    throw std::runtime_error("autonomous delivery/statistics");
  return result;
}

bool same(const Result& left, const Result& right) {
  if (left.routes.size() != right.routes.size() ||
      left.deliveries.size() != right.deliveries.size() ||
      left.stats.tx != right.stats.tx || left.stats.rx != right.stats.rx ||
      left.stats.forwarded != right.stats.forwarded ||
      left.stats.control_tx != right.stats.control_tx ||
      left.stats.control_rx != right.stats.control_rx ||
      left.stats.route_updates != right.stats.route_updates ||
      left.stats.drop_capacity != right.stats.drop_capacity ||
      left.stats.route_buffered != right.stats.route_buffered ||
      left.stats.route_buffer_expired != right.stats.route_buffer_expired ||
      left.stats.route_buffer_overflow != right.stats.route_buffer_overflow ||
      left.energy.initial_uj != right.energy.initial_uj ||
      left.energy.remaining_uj != right.energy.remaining_uj)
    return false;
  for (std::size_t i = 0; i < left.routes.size(); ++i)
    if (left.routes[i].path != right.routes[i].path ||
        left.routes[i].sequence != right.routes[i].sequence ||
        left.routes[i].remaining_energy_uj !=
            right.routes[i].remaining_energy_uj)
      return false;
  for (std::size_t i = 0; i < left.deliveries.size(); ++i) {
    const auto& a = left.deliveries[i];
    const auto& b = right.deliveries[i];
    if (std::tie(a.origin, a.destination, a.sequence, a.time_ns,
                 a.temperature_mdegc) !=
        std::tie(b.origin, b.destination, b.sequence, b.time_ns,
                 b.temperature_mdegc))
      return false;
  }
  return true;
}
}  // namespace

int main() {
  try {
    const auto result = run();
    const auto replay = run();
    if (!same(result, replay)) return 1;
    std::cout << "{\"topology\":\"100-node-chain\",\"discovery\":\"first-packet-buffered-path-vector\",\"nodes\":100,\"route_hops\":"
              << result.routes.front().hops << ",\"route_updates\":"
              << result.stats.route_updates << ",\"control_tx\":"
              << result.stats.control_tx << ",\"control_rx\":"
              << result.stats.control_rx << ",\"delivered\":"
              << result.deliveries.size() << ",\"tx\":"
              << result.stats.tx << ",\"rx\":" << result.stats.rx
              << ",\"forwarded\":" << result.stats.forwarded
              << ",\"route_buffered\":" << result.stats.route_buffered
              << ",\"route_buffer_expired\":"
              << result.stats.route_buffer_expired << ",\"drop_capacity\":"
              << result.stats.drop_capacity << ",\"route_buffer_overflow\":"
              << result.stats.route_buffer_overflow << ",\"initial_uj\":"
              << result.energy.initial_uj
              << ",\"remaining_uj\":" << result.energy.remaining_uj
              << ",\"energy_consumed_uj\":"
              << result.energy.consumed_uj()
              << ",\"deterministic_replay\":true,\"path\":[";
    for (std::size_t i = 0; i < result.routes.front().path.size(); ++i) {
      if (i) std::cout << ',';
      std::cout << result.routes.front().path[i];
    }
    std::cout << "]}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
