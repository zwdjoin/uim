#include "../energy_router.hpp"
#include "../../mvp-s3/mesh.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {
using uim_s3::Mesh;
using uim_s3::Status;

void require(bool condition, int line) {
  if (!condition) {
    std::cerr << "distributed-routing assertion at line " << line << '\n';
    throw std::runtime_error("distributed-routing assertion");
  }
}
#define REQUIRE(value) require((value), __LINE__)

std::unique_ptr<Mesh> make_network(std::uint64_t node_count,
                                   bool ring = false) {
  auto mesh = std::make_unique<Mesh>(
      Mesh::Config{static_cast<std::size_t>(node_count),
                   static_cast<std::size_t>(ring ? 2 : 2)});
  for (std::uint64_t id = 1; id <= node_count; ++id)
    REQUIRE(mesh->add_node(id, {{0, 25000}, {1000, 25100}}) == Status::OK);
  for (std::uint64_t id = 1; id < node_count; ++id)
    REQUIRE(mesh->set_link(id, id + 1, true, 0) == Status::OK);
  if (ring && node_count > 2)
    REQUIRE(mesh->set_link(1, node_count, true, 0) == Status::OK);
  return mesh;
}

void announce_neighbors(Mesh& mesh, std::uint64_t node_count,
                        std::uint64_t at = 0) {
  for (std::uint64_t id = 1; id <= node_count; ++id)
    REQUIRE(mesh.hello(id, at) == Status::OK);
  REQUIRE(mesh.run_until(at + 1) == Status::OK);
}

bool has_route(const Mesh& mesh, std::uint64_t node, std::uint64_t destination,
               std::uint64_t now) {
  return !mesh.routes(node, destination, now).empty();
}

void check_route_vectors(const Mesh& mesh, std::uint64_t node,
                         std::uint64_t destination, std::uint64_t now) {
  const auto learned = mesh.routes(node, destination, now);
  REQUIRE(!learned.empty());
  for (const auto& route : learned) {
    REQUIRE(route.destination == destination);
    REQUIRE(route.next_hop != 0 && route.next_hop != node);
    REQUIRE(route.hops > 0 && route.hops <= 99);
    REQUIRE(route.path.size() == static_cast<std::size_t>(route.hops + 1));
    REQUIRE(route.path.size() <= 100);
    REQUIRE(route.path.front() == node);
    REQUIRE(route.path.back() == destination);
    const std::set<std::uint64_t> unique(route.path.begin(), route.path.end());
    REQUIRE(unique.size() == route.path.size());
    REQUIRE(route.expires_at_ns > now);
  }
}

void two_node_discovery() {
  auto mesh = make_network(2);
  announce_neighbors(*mesh, 2);
  REQUIRE(mesh->routes(1, 2, 1).empty());
  REQUIRE(mesh->discover_route(1, 2, 2, 2) == Status::OK);
  REQUIRE(mesh->run_until(20) == Status::OK);
  check_route_vectors(*mesh, 1, 2, 20);
  REQUIRE(mesh->send_autonomous_sample(1, 2, 2, 21) == Status::OK);
  REQUIRE(mesh->run_until(30) == Status::OK);
  REQUIRE(mesh->deliveries(2).size() == 1);
}

struct SleepRouteResult {
  uim_s3::Stats stats;
  uim_s3::EnergyTotals energy;
  std::vector<uim_s3::Delivery> delivered;
  std::uint64_t next_hop;
};

SleepRouteResult sleep_next_hop_recovery() {
  auto mesh = std::make_unique<Mesh>(Mesh::Config{5, 3});
  for (std::uint64_t id = 1; id <= 5; ++id)
    REQUIRE(mesh->add_node(id, {{0, 25000}, {1000, 25100}}) == Status::OK);
  for (const auto& link : std::vector<std::pair<std::uint64_t, std::uint64_t>>{
           {1, 2}, {2, 5}, {1, 3}, {3, 4}, {4, 5}})
    REQUIRE(mesh->set_link(link.first, link.second, true, 0) == Status::OK);
  REQUIRE(mesh->discover_route(1, 5, 4, 0) == Status::OK);
  REQUIRE(mesh->run_until(40) == Status::OK);
  const auto candidates = mesh->routes(1, 5, 40);
  REQUIRE(candidates.size() >= 2);
  REQUIRE(candidates.front().next_hop == 2);

  REQUIRE(mesh->set_sleeping(2, true, 41) == Status::OK);
  REQUIRE(mesh->run_until(41) == Status::OK);
  REQUIRE(mesh->send_autonomous_sample(1, 5, 4, 42) == Status::OK);
  REQUIRE(mesh->run_until(80) == Status::OK);
  REQUIRE(mesh->stats().drop_sleep >= 1);
  REQUIRE(mesh->selected_next_hop(1, 5) == 2);
  const auto recovered = mesh->routes(1, 5, 80);
  REQUIRE(!recovered.empty());
  REQUIRE(recovered.front().next_hop == 3);

  REQUIRE(mesh->send_autonomous_sample(1, 5, 4, 81) == Status::OK);
  REQUIRE(mesh->run_until(100) == Status::OK);
  REQUIRE(mesh->deliveries(5).size() == 1);
  REQUIRE(mesh->stats().route_switches == 1);
  REQUIRE(mesh->set_sleeping(2, false, 101) == Status::OK);
  REQUIRE(mesh->hello(1, 101) == Status::OK);
  REQUIRE(mesh->hello(2, 101) == Status::OK);
  REQUIRE(mesh->run_until(102) == Status::OK);
  const auto restored_neighbors = mesh->neighbors(1);
  REQUIRE(std::find(restored_neighbors.begin(), restored_neighbors.end(), 2) !=
          restored_neighbors.end());
  REQUIRE(mesh->discover_route(1, 5, 4, 103) == Status::OK);
  REQUIRE(mesh->run_until(130) == Status::OK);
  const auto recovered_routes = mesh->routes(1, 5, 130);
  REQUIRE(!recovered_routes.empty());
  REQUIRE(recovered_routes.front().next_hop == 2);
  REQUIRE(mesh->send_autonomous_sample(1, 5, 4, 131) == Status::OK);
  REQUIRE(mesh->run_until(150) == Status::OK);
  REQUIRE(mesh->deliveries(5).size() == 2);
  REQUIRE(mesh->selected_next_hop(1, 5) == 2);
  REQUIRE(mesh->stats().route_switches == 2);
  return {mesh->stats(), mesh->energy_totals(), mesh->deliveries(5),
          mesh->selected_next_hop(1, 5)};
}

void sleeping_next_hop_is_invalidated_and_replayed_deterministically() {
  const auto first = sleep_next_hop_recovery();
  const auto replay = sleep_next_hop_recovery();
  REQUIRE(first.next_hop == 2 && replay.next_hop == first.next_hop);
  REQUIRE(first.stats.drop_sleep == replay.stats.drop_sleep);
  REQUIRE(first.stats.tx == replay.stats.tx && first.stats.rx == replay.stats.rx);
  REQUIRE(first.stats.forwarded == replay.stats.forwarded);
  REQUIRE(first.stats.drop_link == replay.stats.drop_link);
  REQUIRE(first.stats.drop_capacity == replay.stats.drop_capacity);
  REQUIRE(first.stats.duplicate == replay.stats.duplicate);
  REQUIRE(first.stats.drop_offline == replay.stats.drop_offline);
  REQUIRE(first.stats.drop_ttl == replay.stats.drop_ttl);
  REQUIRE(first.stats.drop_energy == replay.stats.drop_energy);
  REQUIRE(first.stats.control_tx == replay.stats.control_tx);
  REQUIRE(first.stats.control_rx == replay.stats.control_rx);
  REQUIRE(first.stats.route_updates == replay.stats.route_updates);
  REQUIRE(first.stats.drop_route == replay.stats.drop_route);
  REQUIRE(first.stats.route_switches == replay.stats.route_switches);
  REQUIRE(first.stats.route_buffered == replay.stats.route_buffered);
  REQUIRE(first.stats.route_buffer_expired == replay.stats.route_buffer_expired);
  REQUIRE(first.stats.route_buffer_overflow == replay.stats.route_buffer_overflow);
  REQUIRE(first.stats.delivered_hop_count == replay.stats.delivered_hop_count);
  REQUIRE(first.stats.sleep_requests == replay.stats.sleep_requests);
  REQUIRE(first.stats.sleep_approvals == replay.stats.sleep_approvals);
  REQUIRE(first.stats.sleep_vetoes == replay.stats.sleep_vetoes);
  REQUIRE(first.stats.sleep_commits == replay.stats.sleep_commits);
  REQUIRE(first.stats.sleep_wakeups == replay.stats.sleep_wakeups);
  REQUIRE(first.energy.initial_uj == replay.energy.initial_uj);
  REQUIRE(first.energy.remaining_uj == replay.energy.remaining_uj);
  REQUIRE(first.energy.tx_uj == replay.energy.tx_uj);
  REQUIRE(first.energy.rx_uj == replay.energy.rx_uj);
  REQUIRE(first.energy.sample_uj == replay.energy.sample_uj);
  REQUIRE(first.energy.idle_uj == replay.energy.idle_uj);
  REQUIRE(first.energy.sleep_uj == replay.energy.sleep_uj);
  REQUIRE(first.energy.denied == replay.energy.denied);
  REQUIRE(first.delivered.size() == replay.delivered.size());
  for (std::size_t i = 0; i < first.delivered.size(); ++i) {
    REQUIRE(first.delivered[i].origin == replay.delivered[i].origin);
    REQUIRE(first.delivered[i].destination == replay.delivered[i].destination);
    REQUIRE(first.delivered[i].sequence == replay.delivered[i].sequence);
    REQUIRE(first.delivered[i].time_ns == replay.delivered[i].time_ns);
    REQUIRE(first.delivered[i].temperature_mdegc ==
            replay.delivered[i].temperature_mdegc);
  }
}

void discovery_establishes_neighbors_without_hello() {
  auto mesh = make_network(3);
  REQUIRE(mesh->neighbors(1).empty());
  REQUIRE(mesh->discover_route(1, 3, 2, 0) == Status::OK);
  REQUIRE(mesh->run_until(40) == Status::OK);
  check_route_vectors(*mesh, 1, 3, 40);
  REQUIRE(mesh->neighbors(1) == std::vector<std::uint64_t>{2});
  REQUIRE(mesh->send_autonomous_sample(1, 3, 2, 41) == Status::OK);
  REQUIRE(mesh->run_until(50) == Status::OK);
  REQUIRE(mesh->deliveries(3).size() == 1);
}

void first_packet_waits_for_autonomous_route_discovery() {
  auto mesh = make_network(3);
  REQUIRE(mesh->neighbors(1).empty());
  REQUIRE(mesh->routes(1, 3, 0).empty());
  REQUIRE(mesh->send_autonomous_sample(1, 3, 2, 0) == Status::OK);
  REQUIRE(mesh->run_until(40) == Status::OK);
  REQUIRE(mesh->deliveries(3).size() == 1);
  REQUIRE(mesh->deliveries(3).front().sequence == 1);
  REQUIRE(mesh->stats().route_buffered == 1);
  REQUIRE(mesh->stats().route_buffer_expired == 0);
  REQUIRE(mesh->stats().route_buffer_overflow == 0);
  REQUIRE(mesh->stats().control_tx > 0 && mesh->stats().control_rx > 0);
  check_route_vectors(*mesh, 1, 3, 40);
}

void pending_route_samples_expire_and_capacity_is_bounded() {
  Mesh::Config config{2, 2};
  config.max_pending_route_samples_per_node = 2;
  auto mesh = std::make_unique<Mesh>(config);
  REQUIRE(mesh->add_node(1, {{0, 25000}, {1000, 25100}}) == Status::OK);
  REQUIRE(mesh->add_node(2, {{0, 25000}, {1000, 25100}}) == Status::OK);
  for (std::uint64_t at = 0; at < 3; ++at)
    REQUIRE(mesh->send_autonomous_sample(1, 2, 2, at) == Status::OK);
  REQUIRE(mesh->run_until(1001) == Status::OK);
  REQUIRE(mesh->stats().route_buffered == 2);
  REQUIRE(mesh->stats().route_buffer_overflow == 1);
  REQUIRE(mesh->stats().drop_capacity == 1);
  REQUIRE(mesh->stats().route_buffer_expired == 2);
  REQUIRE(mesh->deliveries(2).empty());

  REQUIRE(mesh->set_link(1, 2, true, 1002) == Status::OK);
  REQUIRE(mesh->send_autonomous_sample(1, 2, 2, 1003) == Status::OK);
  REQUIRE(mesh->run_until(1040) == Status::OK);
  REQUIRE(mesh->deliveries(2).size() == 1);
  REQUIRE(mesh->stats().route_buffered == 3);
  REQUIRE(mesh->stats().route_buffer_expired == 2);
}

void chain_discovery(std::uint64_t node_count) {
  auto mesh = make_network(node_count);
  announce_neighbors(*mesh, node_count);
  const auto convergence_deadline = 4 * node_count + 20;
  const auto delivery_deadline = convergence_deadline + 2 * node_count + 5;
  REQUIRE(mesh->discover_route(1, node_count,
                               static_cast<std::uint32_t>(node_count - 1), 2) ==
          Status::OK);
  REQUIRE(mesh->run_until(convergence_deadline) == Status::OK);
  check_route_vectors(*mesh, 1, node_count, convergence_deadline);
  REQUIRE(mesh->send_autonomous_sample(
              1, node_count, static_cast<std::uint32_t>(node_count - 1),
              convergence_deadline + 1) == Status::OK);
  REQUIRE(mesh->run_until(delivery_deadline) == Status::OK);
  REQUIRE(mesh->deliveries(node_count).size() == 1);
  if (node_count == 100) {
    check_route_vectors(*mesh, 50, node_count, delivery_deadline);
  }
}

void grid_discovery() {
  constexpr std::uint64_t side = 10;
  constexpr std::uint64_t node_count = side * side;
  Mesh mesh(Mesh::Config{static_cast<std::size_t>(node_count), 4});
  for (std::uint64_t id = 1; id <= node_count; ++id)
    REQUIRE(mesh.add_node(id, {{0, 25000}, {1000, 25100}}) == Status::OK);
  for (std::uint64_t row = 0; row < side; ++row) {
    for (std::uint64_t column = 0; column < side; ++column) {
      const auto id = row * side + column + 1;
      if (column + 1 < side)
        REQUIRE(mesh.set_link(id, id + 1, true, 0) == Status::OK);
      if (row + 1 < side)
        REQUIRE(mesh.set_link(id, id + side, true, 0) == Status::OK);
    }
  }
  REQUIRE(mesh.discover_route(1, node_count, 100, 1) == Status::OK);
  REQUIRE(mesh.run_until(600) == Status::OK);
  const auto routes = mesh.routes(1, node_count, 600);
  REQUIRE(!routes.empty());
  REQUIRE(std::any_of(routes.begin(), routes.end(), [](const auto& route) {
    return route.hops == 18;
  }));
  REQUIRE(mesh.send_autonomous_sample(1, node_count, 100, 601) == Status::OK);
  REQUIRE(mesh.run_until(650) == Status::OK);
  REQUIRE(mesh.deliveries(node_count).size() == 1);
  REQUIRE(mesh.stats().delivered_hop_count == 18);
}

void autonomous_100_node_ring_discovers_and_fails_over() {
  constexpr std::uint64_t node_count = 100;
  Mesh::Config config{static_cast<std::size_t>(node_count), 2};
  config.routing.route_lease_ns = 10000;
  Mesh mesh(config);
  for (std::uint64_t id = 1; id <= node_count; ++id)
    REQUIRE(mesh.add_node(id, {{0, 25000}, {1000, 25100}}) == Status::OK);
  for (std::uint64_t id = 1; id < node_count; ++id)
    REQUIRE(mesh.set_link(id, id + 1, true, 0) == Status::OK);
  REQUIRE(mesh.set_link(1, node_count, true, 0) == Status::OK);

  REQUIRE(mesh.discover_route(1, node_count, 100, 1) == Status::OK);
  REQUIRE(mesh.run_until(600) == Status::OK);
  const auto initial = mesh.routes(1, node_count, 600);
  REQUIRE(initial.size() == 2);
  REQUIRE(std::any_of(initial.begin(), initial.end(), [](const auto& route) {
    return route.path == std::vector<std::uint64_t>({1, 100});
  }));
  REQUIRE(std::any_of(initial.begin(), initial.end(), [](const auto& route) {
    return route.hops == 99;
  }));
  REQUIRE(mesh.send_autonomous_sample(1, node_count, 100, 601) == Status::OK);
  REQUIRE(mesh.run_until(610) == Status::OK);
  REQUIRE(mesh.deliveries(node_count).size() == 1);
  REQUIRE(mesh.stats().delivered_hop_count == 1);

  REQUIRE(mesh.set_link(1, node_count, false, 620) == Status::OK);
  REQUIRE(mesh.send_autonomous_sample(1, node_count, 100, 621) == Status::OK);
  REQUIRE(mesh.run_until(900) == Status::OK);
  const auto recovered = mesh.routes(1, node_count, 900);
  REQUIRE(std::any_of(recovered.begin(), recovered.end(), [](const auto& route) {
    return route.next_hop == 2 && route.hops == 99;
  }));
  REQUIRE(mesh.send_autonomous_sample(1, node_count, 100, 901) == Status::OK);
  REQUIRE(mesh.run_until(1200) == Status::OK);
  REQUIRE(mesh.deliveries(node_count).size() == 2);
  REQUIRE(mesh.stats().delivered_hop_count == 100);
}

void alternate_after_link_failure() {
  auto mesh = make_network(4, true);
  announce_neighbors(*mesh, 4);
  REQUIRE(mesh->discover_route(1, 3, 4, 2) == Status::OK);
  REQUIRE(mesh->run_until(100) == Status::OK);
  const auto initial = mesh->routes(1, 3, 100);
  REQUIRE(initial.size() >= 2);
  const auto first_hop = initial.front().next_hop;
  REQUIRE(mesh->set_link(1, first_hop, false, 101) == Status::OK);
  REQUIRE(mesh->run_until(102) == Status::OK);
  REQUIRE(mesh->send_autonomous_sample(1, 3, 4, 103) == Status::OK);
  REQUIRE(mesh->run_until(120) == Status::OK);
  const auto after_failure = mesh->routes(1, 3, 120);
  REQUIRE(std::any_of(after_failure.begin(), after_failure.end(),
                      [&](const auto& route) {
                        return route.next_hop != first_hop;
                      }));
  REQUIRE(mesh->send_autonomous_sample(1, 3, 4, 121) == Status::OK);
  REQUIRE(mesh->run_until(140) == Status::OK);
  REQUIRE(mesh->deliveries(3).size() == 1);
}

void automatic_failover_after_neighbor_offline() {
  auto mesh = make_network(4, true);
  announce_neighbors(*mesh, 4);
  REQUIRE(mesh->discover_route(1, 3, 4, 2) == Status::OK);
  REQUIRE(mesh->run_until(80) == Status::OK);
  REQUIRE(mesh->routes(1, 3, 80).size() == 2);
  REQUIRE(mesh->routes(1, 3, 80).front().next_hop == 2);
  REQUIRE(mesh->set_online(2, false, 81) == Status::OK);
  REQUIRE(mesh->run_until(82) == Status::OK);
  REQUIRE(mesh->send_autonomous_sample(1, 3, 4, 83) == Status::OK);
  REQUIRE(mesh->run_until(120) == Status::OK);
  const auto failover = mesh->routes(1, 3, 120);
  REQUIRE(std::any_of(failover.begin(), failover.end(),
                      [](const auto& route) { return route.next_hop == 4; }));
  REQUIRE(mesh->send_autonomous_sample(1, 3, 4, 121) == Status::OK);
  REQUIRE(mesh->run_until(140) == Status::OK);
  REQUIRE(mesh->deliveries(3).size() == 1);
}

void energy_and_quality_policies_use_discovered_routes() {
  auto make_diamond = [](uim_s3::RoutePolicy policy,
                         std::uint16_t weak_quality,
                         bool expensive_forwarder = false) {
    uim_s3::Mesh::Config config{4, 2};
    config.routing.policy = policy;
    config.routing.low_energy_threshold_uj = 5000;
    config.routing.low_energy_penalty = 1000000;
    config.routing.forward_energy_weight = 0;
    config.routing.link_quality_weight = 10000;
    if (policy == uim_s3::RoutePolicy::ENERGY_AND_QUALITY)
      config.routing.forward_energy_weight = expensive_forwarder ? 1000 : 1;
    if (expensive_forwarder)
      config.routing.low_energy_threshold_uj = 0;
    auto mesh = std::make_unique<Mesh>(config);
    for (std::uint64_t id = 1; id <= 4; ++id) {
      uim_energy::Config energy;
      energy.initial_uj = id == 2 && !expensive_forwarder ? 3000 : 100000;
      if (expensive_forwarder && id == 2) {
        energy.tx_uj = 1000;
        energy.rx_uj = 1000;
      }
      if (expensive_forwarder && id == 3) {
        energy.tx_uj = 10;
        energy.rx_uj = 10;
      }
      energy.idle_uw = 0;
      energy.sleep_uw = 0;
      REQUIRE(mesh->add_node(id, {{0, 25000}}, energy) == Status::OK);
    }
    REQUIRE(mesh->set_link(1, 2, true, 0, weak_quality) == Status::OK);
    REQUIRE(mesh->set_link(2, 4, true, 0, weak_quality) == Status::OK);
    REQUIRE(mesh->set_link(1, 3, true, 0, 950) == Status::OK);
    REQUIRE(mesh->set_link(3, 4, true, 0, 950) == Status::OK);
    return mesh;
  };

  auto shortest = make_diamond(uim_s3::RoutePolicy::SHORTEST, 1000);
  auto energy_aware = make_diamond(uim_s3::RoutePolicy::ENERGY_AWARE, 1000);
  auto quality_aware = make_diamond(uim_s3::RoutePolicy::LINK_QUALITY, 700);
  auto combined = make_diamond(uim_s3::RoutePolicy::ENERGY_AND_QUALITY, 700);
  for (auto* mesh : {shortest.get(), energy_aware.get(), quality_aware.get(),
                     combined.get()}) {
    REQUIRE(mesh->discover_route(1, 4, 3, 1) == Status::OK);
    REQUIRE(mesh->run_until(40) == Status::OK);
    REQUIRE(mesh->routes(1, 4, 40).size() == 2);
  }
  REQUIRE(shortest->routes(1, 4, 40).front().path ==
          std::vector<std::uint64_t>({1, 2, 4}));
  REQUIRE(energy_aware->routes(1, 4, 40).front().remaining_energy_uj < 5000);
  REQUIRE(energy_aware->send_autonomous_sample(1, 4, 2, 41) == Status::OK);
  REQUIRE(energy_aware->run_until(50) == Status::OK);
  REQUIRE(energy_aware->deliveries(4).size() == 1);
  REQUIRE(energy_aware->selected_next_hop(1, 4) == 3);
  const auto quality_routes = quality_aware->routes(1, 4, 40);
  REQUIRE(std::any_of(quality_routes.begin(), quality_routes.end(),
                      [](const auto& route) {
                        return route.link_quality_per_mille == 950;
                      }));
  REQUIRE(quality_aware->send_autonomous_sample(1, 4, 2, 41) == Status::OK);
  REQUIRE(quality_aware->run_until(50) == Status::OK);
  REQUIRE(quality_aware->deliveries(4).size() == 1);
  REQUIRE(quality_aware->selected_next_hop(1, 4) == 3);
  REQUIRE(combined->send_autonomous_sample(1, 4, 2, 41) == Status::OK);
  REQUIRE(combined->run_until(50) == Status::OK);
  REQUIRE(combined->deliveries(4).size() == 1);
  REQUIRE(combined->selected_next_hop(1, 4) == 3);
  const auto combined_routes = combined->routes(1, 4, 50);
  REQUIRE(std::any_of(combined_routes.begin(), combined_routes.end(),
                      [](const auto& route) {
                        return route.expected_forward_energy_uj > 0;
                      }));

  auto forwarding_cost = make_diamond(
      uim_s3::RoutePolicy::ENERGY_AND_QUALITY, 1000, true);
  REQUIRE(forwarding_cost->discover_route(1, 4, 3, 1) == Status::OK);
  REQUIRE(forwarding_cost->run_until(40) == Status::OK);
  const auto cost_routes = forwarding_cost->routes(1, 4, 40);
  REQUIRE(cost_routes.size() == 2);
  const auto costly_node2 = std::find_if(
      cost_routes.begin(), cost_routes.end(), [](const auto& route) {
        return route.next_hop == 2;
      });
  const auto low_cost_node3 = std::find_if(
      cost_routes.begin(), cost_routes.end(), [](const auto& route) {
        return route.next_hop == 3;
      });
  REQUIRE(costly_node2 != cost_routes.end());
  REQUIRE(low_cost_node3 != cost_routes.end());
  REQUIRE(costly_node2->expected_forward_energy_uj >
          low_cost_node3->expected_forward_energy_uj);
  REQUIRE(forwarding_cost->send_autonomous_sample(1, 4, 2, 41) ==
          Status::OK);
  REQUIRE(forwarding_cost->run_until(50) == Status::OK);
  REQUIRE(forwarding_cost->deliveries(4).size() == 1);
  REQUIRE(forwarding_cost->selected_next_hop(1, 4) == 3);
}

void repeated_no_route_traffic_is_throttled() {
  auto mesh = std::make_unique<Mesh>(Mesh::Config{2, 2});
  REQUIRE(mesh->add_node(1, {{0, 25000}, {1000, 25100}}) == Status::OK);
  REQUIRE(mesh->add_node(2, {{0, 25000}, {1000, 25100}}) == Status::OK);
  for (std::uint64_t at = 0; at < 10; ++at)
    REQUIRE(mesh->send_autonomous_sample(1, 2, 2, at) == Status::OK);
  REQUIRE(mesh->run_until(30) == Status::OK);
  REQUIRE(mesh->deliveries(2).empty());
  REQUIRE(mesh->stats().control_tx == 1);
  REQUIRE(mesh->send_autonomous_sample(1, 2, 2, 51) == Status::OK);
  REQUIRE(mesh->run_until(60) == Status::OK);
  REQUIRE(mesh->stats().control_tx == 2);
}

void discovery_rejects_overflow_and_invalid_backoff() {
  auto mesh = make_network(2);
  REQUIRE(mesh->discover_route(1, 2, 2, UINT64_MAX - 999) ==
          Status::OVERFLOW_ERROR);

  Mesh::Config short_lease_config{2, 2};
  short_lease_config.routing.route_lease_ns = 10;
  Mesh short_lease(short_lease_config);
  REQUIRE(short_lease.add_node(1, {{0, 25000}}) == Status::OK);
  REQUIRE(short_lease.add_node(2, {{0, 25000}}) == Status::OK);
  REQUIRE(short_lease.discover_route(1, 2, 2, UINT64_MAX - 49) ==
          Status::OVERFLOW_ERROR);

  uim_s3::Mesh::Config config{2, 2};
  config.routing.discovery_backoff_ns = 0;
  bool rejected = false;
  try {
    Mesh invalid(config);
  } catch (const std::invalid_argument&) {
    rejected = true;
  }
  REQUIRE(rejected);
}

void partition_and_remerge() {
  auto mesh = make_network(4);
  announce_neighbors(*mesh, 4);
  REQUIRE(mesh->discover_route(1, 4, 4, 2) == Status::OK);
  REQUIRE(mesh->run_until(80) == Status::OK);
  REQUIRE(has_route(*mesh, 1, 4, 80));

  REQUIRE(mesh->set_online(2, false, 81) == Status::OK);
  REQUIRE(mesh->run_until(82) == Status::OK);
  REQUIRE(mesh->send_autonomous_sample(1, 4, 4, 83) == Status::OK);
  REQUIRE(mesh->run_until(100) == Status::OK);
  REQUIRE(mesh->deliveries(4).empty());
  REQUIRE(mesh->run_until(160) == Status::OK);
  REQUIRE(!has_route(*mesh, 1, 4, 160));

  REQUIRE(mesh->set_online(2, true, 161) == Status::OK);
  REQUIRE(mesh->hello(1, 161) == Status::OK);
  REQUIRE(mesh->hello(2, 161) == Status::OK);
  REQUIRE(mesh->hello(3, 161) == Status::OK);
  REQUIRE(mesh->hello(4, 161) == Status::OK);
  REQUIRE(mesh->run_until(162) == Status::OK);
  REQUIRE(mesh->send_autonomous_sample(1, 4, 4, 163) == Status::OK);
  REQUIRE(mesh->run_until(220) == Status::OK);
  REQUIRE(has_route(*mesh, 1, 4, 220));
  REQUIRE(mesh->send_autonomous_sample(1, 4, 4, 221) == Status::OK);
  REQUIRE(mesh->run_until(240) == Status::OK);
  REQUIRE(mesh->deliveries(4).size() == 2);
}

struct ReplayResult {
  std::vector<std::vector<std::uint64_t>> paths;
  std::vector<std::tuple<std::uint64_t, std::uint64_t, std::uint64_t>> deliveries;
  std::uint64_t tx = 0;
  std::uint64_t rx = 0;
  std::uint64_t control_tx = 0;
  std::uint64_t control_rx = 0;
  std::uint64_t route_updates = 0;
  std::uint64_t remaining = 0;
};

ReplayResult run_replay() {
  auto mesh = make_network(8, true);
  announce_neighbors(*mesh, 8);
  REQUIRE(mesh->discover_route(1, 5, 8, 2) == Status::OK);
  REQUIRE(mesh->run_until(200) == Status::OK);
  ReplayResult result;
  for (const auto& route : mesh->routes(1, 5, 200))
    result.paths.push_back(route.path);
  REQUIRE(mesh->send_autonomous_sample(1, 5, 8, 201) == Status::OK);
  REQUIRE(mesh->run_until(220) == Status::OK);
  for (const auto& delivery : mesh->deliveries(5))
    result.deliveries.emplace_back(delivery.origin, delivery.destination,
                                   delivery.sequence);
  const auto stats = mesh->stats();
  result.tx = stats.tx;
  result.rx = stats.rx;
  result.control_tx = stats.control_tx;
  result.control_rx = stats.control_rx;
  result.route_updates = stats.route_updates;
  result.remaining = mesh->energy_totals().remaining_uj;
  return result;
}

void deterministic_replay_and_capacity() {
  const auto first = run_replay();
  const auto second = run_replay();
  REQUIRE(first.paths == second.paths);
  REQUIRE(first.deliveries == second.deliveries);
  REQUIRE(first.tx == second.tx && first.rx == second.rx);
  REQUIRE(first.control_tx > 0 && first.control_rx > 0);
  REQUIRE(first.control_tx == second.control_tx &&
          first.control_rx == second.control_rx &&
          first.route_updates == second.route_updates);
  REQUIRE(first.remaining == second.remaining);

  auto mesh = make_network(2);
  REQUIRE(mesh->discover_route(1, 2, 0, 0) == Status::INVALID);
  REQUIRE(mesh->discover_route(1, 2, 101, 0) == Status::INVALID);
  REQUIRE(mesh->discover_route(1, 3, 2, 0) == Status::INVALID);
}

}  // namespace

int main() {
  try {
    two_node_discovery();
    sleeping_next_hop_is_invalidated_and_replayed_deterministically();
    discovery_establishes_neighbors_without_hello();
    first_packet_waits_for_autonomous_route_discovery();
    pending_route_samples_expire_and_capacity_is_bounded();
    chain_discovery(10);
    chain_discovery(100);
    grid_discovery();
    autonomous_100_node_ring_discovers_and_fails_over();
    alternate_after_link_failure();
    automatic_failover_after_neighbor_offline();
    energy_and_quality_policies_use_discovered_routes();
    repeated_no_route_traffic_is_throttled();
    discovery_rejects_overflow_and_invalid_backoff();
    partition_and_remerge();
    deterministic_replay_and_capacity();
    return 0;
  } catch (const std::exception&) {
    return 1;
  }
}
