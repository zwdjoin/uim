#include "../energy_router.hpp"
#include "mesh.hpp"

#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
void require(bool condition, int line) {
  if (!condition) {
    std::cerr << "energy-routing assertion at line " << line << '\n';
    throw std::runtime_error("energy-routing assertion");
  }
}
#define REQUIRE(value) require((value), __LINE__)

uim_s4::RouteCandidate candidate(std::uint64_t neighbor,
                                 std::uint64_t energy,
                                 std::vector<std::uint64_t> path,
                                 std::uint16_t quality = 1000) {
  uim_s4::RouteCandidate value;
  value.neighbor_id = neighbor;
  value.remaining_energy_uj = energy;
  value.expected_forward_energy_uj = 1000;
  value.link_quality_per_mille = quality;
  value.advertised_path = std::move(path);
  return value;
}

std::unique_ptr<uim_s3::Mesh> make_diamond() {
  auto mesh = std::make_unique<uim_s3::Mesh>(uim_s3::Mesh::Config{4, 3});
  for (std::uint64_t id = 1; id <= 4; ++id)
    REQUIRE(mesh->add_node(id, {{0, 25000}}) == uim_s3::Status::OK);
  REQUIRE(mesh->set_link(1, 2, true, 0) == uim_s3::Status::OK);
  REQUIRE(mesh->set_link(2, 4, true, 0) == uim_s3::Status::OK);
  REQUIRE(mesh->set_link(1, 3, true, 0) == uim_s3::Status::OK);
  REQUIRE(mesh->set_link(3, 4, true, 0) == uim_s3::Status::OK);
  REQUIRE(mesh->run_until(0) == uim_s3::Status::OK);
  return mesh;
}

std::vector<uim_s4::RouteCandidate> local_routes(const uim_s3::Mesh& mesh,
                                                  std::uint64_t destination,
                                                  std::uint64_t now) {
  std::vector<uim_s4::RouteCandidate> result;
  for (const auto& ad : mesh.route_advertisements(1, destination, now)) {
    auto value = candidate(ad.neighbor_id, ad.remaining_energy_uj, ad.path,
                           ad.link_quality_per_mille);
    value.expected_forward_energy_uj = ad.expected_forward_energy_uj;
    value.expires_at_ns = ad.expires_at_ns;
    result.push_back(std::move(value));
  }
  return result;
}

void received_advertisements_are_local() {
  auto mesh = make_diamond();
  REQUIRE(mesh->advertise_route(2, 4, {2, 4}, 200, 900, 10, 0) ==
          uim_s3::Status::OK);
  REQUIRE(mesh->advertise_route(3, 4, {3, 4}, 300, 800, 10, 0) ==
          uim_s3::Status::OK);
  REQUIRE(mesh->run_until(1) == uim_s3::Status::OK);
  const auto local = mesh->route_advertisements(1, 4, 1);
  REQUIRE(local.size() == 2);
  REQUIRE(local[0].neighbor_id == 2 && local[0].remaining_energy_uj == 999900);
  REQUIRE(local[1].neighbor_id == 3 && local[1].remaining_energy_uj == 999900);
  REQUIRE(mesh->route_advertisements(3, 4, 1).empty());
  REQUIRE(mesh->route_advertisements(1, 4, 10).empty());
}

void strategy_cases() {
  uim_s4::EnergyRouteConfig config;
  config.hop_cost = 100;
  config.low_energy_threshold_uj = 100000;
  config.low_energy_penalty = 500000;
  config.switch_hysteresis = 1500;
  config.minimum_local_energy_uj = 1000;
  uim_s4::EnergyRouter router(config);

  // Four-node diamond: both advertised routes have two hops. The path through
  // node 2 has a healthier reserve, so the low-energy node 3 is avoided.
  const std::vector<uim_s4::RouteCandidate> diamond{
      candidate(2, 900000, {2, 4}), candidate(3, 10000, {3, 4})};
  auto decision = router.choose(1, 4, 900000, diamond, 10);
  REQUIRE(decision.found && decision.next_hop == 2);
  REQUIRE(decision.path == std::vector<std::uint64_t>({1, 2, 4}));

  // Unavailable, sleeping, and stale advertisements are excluded. Freshness
  // is checked against the supplied virtual time.
  auto filtered = diamond;
  filtered[0].online = false;
  filtered[1].sleeping = true;
  REQUIRE(!router.choose(1, 4, 900000, filtered, 10).found);
  filtered = diamond;
  filtered[0].expires_at_ns = 10;
  REQUIRE(router.choose(1, 4, 900000, filtered, 10).next_hop == 3);
  REQUIRE(!router.choose(1, 4, 999, diamond, 10).found);
  auto insufficient = diamond;
  insufficient[0].remaining_energy_uj = 500;
  insufficient[0].expected_forward_energy_uj = 1000;
  REQUIRE(router.choose(1, 4, 900000, insufficient, 10).next_hop == 3);

  // A new route is adopted only when its score clears the hysteresis margin;
  // exact ties are resolved by the advertised path, not input order.
  uim_s4::EnergyRouter stable(config);
  auto tied = std::vector<uim_s4::RouteCandidate>{
      candidate(3, 900000, {3, 4}), candidate(2, 900000, {2, 4})};
  decision = stable.choose(1, 4, 900000, tied, 0);
  REQUIRE(decision.next_hop == 2);
  auto slight_gain = tied;
  slight_gain[1].link_quality_per_mille = 999;
  REQUIRE(stable.choose(1, 4, 900000, slight_gain, 1).next_hop == 2);
  REQUIRE(stable.route_changes() == 0);
  auto material_gain = tied;
  material_gain[1].link_quality_per_mille = 998;
  REQUIRE(stable.choose(1, 4, 900000, material_gain, 2).next_hop == 3);
  REQUIRE(stable.route_changes() == 1);

  // Reject looping, duplicate-node, malformed, and overlong path vectors.
  std::vector<uim_s4::RouteCandidate> bad{
      candidate(2, 900000, {2, 1, 4}),
      candidate(2, 900000, {2, 3, 2, 4}),
      candidate(2, 900000, {2, 3})};
  REQUIRE(!router.choose(1, 4, 900000, bad, 10).found);
  std::vector<std::uint64_t> path_99;
  for (std::uint64_t id = 2; id <= 100; ++id) path_99.push_back(id);
  path_99.back() = 101;
  const std::vector<uim_s4::RouteCandidate> max_path{
      candidate(2, 900000, path_99)};
  auto max_decision = router.choose(1, 101, 900000, max_path, 10);
  REQUIRE(max_decision.found && max_decision.path.size() == 100);
  path_99.push_back(102);
  REQUIRE(!router.choose(1, 102, 900000,
                         {candidate(2, 900000, path_99)}, 10).found);

  // Replaying the same local advertisements and virtual times produces the
  // same path, score, and route-change count.
  uim_s4::EnergyRouter first(config), replay(config);
  const auto a = first.choose(1, 4, 900000, diamond, 10);
  const auto b = replay.choose(1, 4, 900000, diamond, 10);
  REQUIRE(a.found == b.found && a.next_hop == b.next_hop && a.path == b.path &&
          a.score == b.score && first.route_changes() == replay.route_changes());
}

void routed_mesh_integration() {
  auto mesh = make_diamond();
  REQUIRE(mesh->advertise_route(2, 4, {2, 4}, 200, 1000, 1000, 0) ==
          uim_s3::Status::OK);
  REQUIRE(mesh->advertise_route(3, 4, {3, 4}, 200, 1000, 1000, 0) ==
          uim_s3::Status::OK);
  REQUIRE(mesh->run_until(1) == uim_s3::Status::OK);
  uim_s4::EnergyRouteConfig config;
  config.hop_cost = 100;
  config.low_energy_threshold_uj = 100000;
  config.low_energy_penalty = 500000;
  uim_s4::EnergyRouter router(config);
  const auto both_paths = local_routes(*mesh, 4, 1);
  auto route = router.choose(1, 4, 999900, both_paths, 1);
  REQUIRE(route.found && route.path == std::vector<std::uint64_t>({1, 2, 4}));
  REQUIRE(mesh->send_routed_sample(1, 4, route.path, 1) == uim_s3::Status::OK);
  REQUIRE(mesh->run_until(10) == uim_s3::Status::OK);
  REQUIRE(mesh->deliveries(4).size() == 1);
  REQUIRE(mesh->energy(3).tx_uj == 100 && mesh->energy(3).rx_uj == 0);

  // The selected relay goes offline. Sending on the old path drops; updated
  // local advertisement selects the other branch and restores delivery.
  REQUIRE(mesh->set_online(2, false, 11) == uim_s3::Status::OK);
  REQUIRE(mesh->run_until(11) == uim_s3::Status::OK);
  REQUIRE(mesh->send_routed_sample(1, 4, route.path, 12) == uim_s3::Status::OK);
  REQUIRE(mesh->run_until(20) == uim_s3::Status::OK);
  REQUIRE(mesh->deliveries(4).size() == 1);
  REQUIRE(mesh->stats().drop_offline == 1);

  const auto after_failure = local_routes(*mesh, 4, 20);
  REQUIRE(after_failure.size() == 1 && after_failure.front().neighbor_id == 3);
  route = router.choose(1, 4, 999650, after_failure, 20);
  REQUIRE(route.found && route.path == std::vector<std::uint64_t>({1, 3, 4}));
  REQUIRE(mesh->send_routed_sample(1, 4, route.path, 21) == uim_s3::Status::OK);
  REQUIRE(mesh->run_until(34) == uim_s3::Status::OK);
  REQUIRE(mesh->deliveries(4).size() == 2);
  REQUIRE(mesh->deliveries(4).back().origin == 1);
  REQUIRE(mesh->energy(3).tx_uj > 0 && mesh->energy(3).rx_uj > 0);
  REQUIRE(router.route_changes() == 1);
}
}  // namespace

int main() {
  try {
    strategy_cases();
    received_advertisements_are_local();
    routed_mesh_integration();
    std::cout << "energy-aware diamond, failover, bounds, hysteresis and replay passed\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
