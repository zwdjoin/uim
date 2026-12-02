#include "../mvp-s3/mesh.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {
constexpr std::uint64_t kNodeCount = 100;
constexpr std::uint64_t kSource = 1;
constexpr std::uint64_t kDestination = 51;
constexpr std::uint64_t kDiscoveryEndNs = 250;
constexpr std::uint64_t kMessageIntervalNs = 500;
constexpr std::uint64_t kMessageCompletionWindowNs = 110;
constexpr std::uint64_t kMaxRecoveryProbes = 5;
constexpr std::uint64_t kRecoveryProbeWindowNs = 400;

struct Result {
  uim_s3::RoutePolicy policy = uim_s3::RoutePolicy::SHORTEST;
  std::uint64_t discovery_control_tx = 0;
  std::uint64_t discovery_control_rx = 0;
  std::uint64_t first_hop = 0;
  std::uint64_t attempts_until_depletion = 0;
  std::uint64_t delivered_until_depletion = 0;
  std::uint64_t first_depletion_node = 0;
  std::uint64_t first_depletion_at_ns = 0;
  std::uint64_t operational_duration_ns = 0;
  std::uint64_t tx_until_depletion = 0;
  std::uint64_t rx_until_depletion = 0;
  std::uint64_t forwarded_until_depletion = 0;
  std::uint64_t control_tx_until_depletion = 0;
  std::uint64_t control_rx_until_depletion = 0;
  std::uint64_t drop_energy_until_depletion = 0;
  std::uint64_t drop_route_until_depletion = 0;
  std::uint64_t initial_energy_uj = 0;
  std::uint64_t consumed_until_depletion_uj = 0;
  std::uint64_t remaining_until_depletion_uj = 0;
  std::uint64_t minimum_remaining_until_depletion_uj = 0;
  std::uint64_t energy_per_success_until_depletion_uj = 0;
  std::uint64_t route_switches_until_depletion = 0;
  std::uint64_t first_depletion_mesh_time_ns = 0;
  bool recovered_after_failure = false;
  std::uint64_t recovery_probes = 0;
  std::uint64_t recovery_time_ns = 0;
  std::uint64_t routes_after_recovery = 0;
  std::uint64_t final_control_tx = 0;
  std::uint64_t final_control_rx = 0;
  std::uint64_t final_route_switches = 0;
  std::uint64_t final_drop_offline = 0;
  bool physical_pair_connectivity_expected = true;
};

uim_energy::Config energy_config(std::uint64_t initial_uj) {
  uim_energy::Config config;
  config.initial_uj = initial_uj;
  config.tx_uj = 100;
  config.rx_uj = 50;
  config.sample_uj = 25;
  config.idle_uw = 0;
  config.sleep_uw = 0;
  return config;
}

void configure_mesh(uim_s3::Mesh& mesh) {
  for (std::uint64_t id = 1; id <= kNodeCount; ++id) {
    const auto initial = id == 2 ? 15000 : 20000;
    if (mesh.add_node(id, {{0, 25000}, {1000, 25100}},
                      energy_config(initial)) != uim_s3::Status::OK)
      throw std::runtime_error("failed to add node");
  }
  for (std::uint64_t id = 1; id < kNodeCount; ++id)
    if (mesh.set_link(id, id + 1, true, 0) != uim_s3::Status::OK)
      throw std::runtime_error("failed to add ring link");
  if (mesh.set_link(1, kNodeCount, true, 0) != uim_s3::Status::OK)
    throw std::runtime_error("failed to close ring");
}

std::uint64_t first_empty_node(const uim_s3::Mesh& mesh) {
  for (std::uint64_t id = 1; id <= kNodeCount; ++id)
    if (mesh.energy(id).remaining_uj == 0) return id;
  return 0;
}

Result run(uim_s3::RoutePolicy policy) {
  uim_s3::Mesh::Config config{100, 2, energy_config(20000)};
  config.routing.policy = policy;
  config.routing.low_energy_threshold_uj = 18000;
  config.routing.low_energy_penalty = 10000000;
  config.routing.forward_energy_weight = 1000;
  config.routing.route_lease_ns = 1000000000;
  config.routing.discovery_backoff_ns = 50;
  uim_s3::Mesh mesh(config);
  configure_mesh(mesh);
  if (mesh.discover_route(kSource, kDestination, 50, 1) !=
          uim_s3::Status::OK ||
      mesh.run_until(kDiscoveryEndNs) != uim_s3::Status::OK)
    throw std::runtime_error("initial route discovery failed");
  const auto initial_routes = mesh.routes(kSource, kDestination,
                                           kDiscoveryEndNs);
  if (initial_routes.size() != 2 || initial_routes[0].hops != 50 ||
      initial_routes[1].hops != 50)
    throw std::runtime_error("ring did not discover two equal-hop routes");
  const auto discovery_stats = mesh.stats();

  Result result;
  result.policy = policy;
  result.discovery_control_tx = discovery_stats.control_tx;
  result.discovery_control_rx = discovery_stats.control_rx;
  const auto first_send = kDiscoveryEndNs + 1;
  for (std::uint64_t index = 0; index < 10000; ++index) {
    const auto at = first_send + index * kMessageIntervalNs;
    if (mesh.send_autonomous_sample(kSource, kDestination, 50, at) !=
        uim_s3::Status::OK)
      throw std::runtime_error("failed to enqueue lifetime sample");
    if (index == 0) {
      if (mesh.run_until(at) != uim_s3::Status::OK)
        throw std::runtime_error("failed to start first sample");
      result.first_hop = mesh.selected_next_hop(kSource, kDestination);
    }
    ++result.attempts_until_depletion;
    bool depleted = false;
    for (std::uint64_t tick = at + 1;
         tick <= at + kMessageCompletionWindowNs; ++tick) {
      if (mesh.run_until(tick) != uim_s3::Status::OK)
        throw std::runtime_error("lifetime event processing failed");
      const auto empty = first_empty_node(mesh);
      if (empty) {
        result.first_depletion_node = empty;
        result.first_depletion_at_ns = mesh.now();
        depleted = true;
        break;
      }
    }
    if (depleted) break;
    const auto delivered = mesh.deliveries(kDestination).size();
    result.delivered_until_depletion = delivered;
    const auto next_at = first_send + (index + 1) * kMessageIntervalNs;
    if (mesh.now() < next_at - 1 &&
        mesh.run_until(next_at - 1) != uim_s3::Status::OK)
      throw std::runtime_error("failed to advance to next load interval");
  }
  if (!result.first_depletion_node)
    throw std::runtime_error("lifetime guard reached before energy stop");
  result.delivered_until_depletion = mesh.deliveries(kDestination).size();
  result.first_depletion_mesh_time_ns = mesh.now();
  result.operational_duration_ns = result.first_depletion_at_ns -
                                   kDiscoveryEndNs;
  const auto lifetime_stats = mesh.stats();
  result.tx_until_depletion = lifetime_stats.tx;
  result.rx_until_depletion = lifetime_stats.rx;
  result.forwarded_until_depletion = lifetime_stats.forwarded;
  result.control_tx_until_depletion = lifetime_stats.control_tx;
  result.control_rx_until_depletion = lifetime_stats.control_rx;
  result.drop_energy_until_depletion = lifetime_stats.drop_energy;
  result.drop_route_until_depletion = lifetime_stats.drop_route;
  result.route_switches_until_depletion = lifetime_stats.route_switches;
  const auto totals = mesh.energy_totals();
  result.initial_energy_uj = totals.initial_uj;
  result.consumed_until_depletion_uj = totals.consumed_uj();
  result.remaining_until_depletion_uj = totals.remaining_uj;
  result.minimum_remaining_until_depletion_uj = UINT64_MAX;
  for (std::uint64_t id = 1; id <= kNodeCount; ++id)
    result.minimum_remaining_until_depletion_uj = std::min(
        result.minimum_remaining_until_depletion_uj,
        mesh.energy(id).remaining_uj);
  if (result.delivered_until_depletion)
    result.energy_per_success_until_depletion_uj =
        result.consumed_until_depletion_uj /
        result.delivered_until_depletion;

  // The experiment models zero-energy shutdown explicitly. Mesh tracks an
  // energy ledger but does not itself transition an exhausted device offline.
  const auto drain_end = result.first_depletion_mesh_time_ns +
                         kMessageCompletionWindowNs;
  if (mesh.now() < drain_end && mesh.run_until(drain_end) != uim_s3::Status::OK)
    throw std::runtime_error("failed to drain in-flight sample");
  const auto offline_at = mesh.now() + 1;
  if (mesh.set_online(result.first_depletion_node, false, offline_at) !=
          uim_s3::Status::OK ||
      mesh.run_until(offline_at) != uim_s3::Status::OK)
    throw std::runtime_error("failed to disable depleted device");

  const auto delivered_before_recovery = mesh.deliveries(kDestination).size();
  const auto recovery_start = mesh.now() + 1;
  for (std::uint64_t probe = 0; probe < kMaxRecoveryProbes; ++probe) {
    const auto at = recovery_start + probe * kMessageIntervalNs;
    if (mesh.send_autonomous_sample(kSource, kDestination, 50, at) !=
        uim_s3::Status::OK)
      throw std::runtime_error("failed to enqueue recovery probe");
    const auto end = at + kRecoveryProbeWindowNs;
    for (std::uint64_t tick = at; tick <= end; ++tick) {
      if (tick < mesh.now()) continue;
      if (mesh.run_until(tick) != uim_s3::Status::OK)
        throw std::runtime_error("recovery event processing failed");
      if (mesh.deliveries(kDestination).size() > delivered_before_recovery) {
        result.recovered_after_failure = true;
        result.recovery_probes = probe + 1;
        result.recovery_time_ns = mesh.now() - offline_at;
        break;
      }
    }
    if (result.recovered_after_failure) break;
    result.recovery_probes = probe + 1;
  }
  result.routes_after_recovery =
      mesh.routes(kSource, kDestination, mesh.now()).size();
  const auto final_stats = mesh.stats();
  result.final_control_tx = final_stats.control_tx;
  result.final_control_rx = final_stats.control_rx;
  result.final_route_switches = final_stats.route_switches;
  result.final_drop_offline = final_stats.drop_offline;
  return result;
}

bool same(const Result& a, const Result& b) {
  return std::tie(a.discovery_control_tx, a.discovery_control_rx, a.first_hop,
                  a.attempts_until_depletion, a.delivered_until_depletion,
                  a.first_depletion_node, a.first_depletion_at_ns,
                  a.operational_duration_ns, a.tx_until_depletion,
                  a.rx_until_depletion, a.forwarded_until_depletion,
                  a.control_tx_until_depletion, a.control_rx_until_depletion,
                  a.drop_energy_until_depletion, a.drop_route_until_depletion,
                  a.initial_energy_uj, a.consumed_until_depletion_uj,
                  a.remaining_until_depletion_uj,
                  a.minimum_remaining_until_depletion_uj,
                  a.energy_per_success_until_depletion_uj,
                  a.route_switches_until_depletion,
                  a.recovered_after_failure, a.recovery_probes,
                  a.recovery_time_ns, a.routes_after_recovery,
                  a.final_control_tx, a.final_control_rx,
                  a.final_route_switches, a.final_drop_offline) ==
         std::tie(b.discovery_control_tx, b.discovery_control_rx, b.first_hop,
                  b.attempts_until_depletion, b.delivered_until_depletion,
                  b.first_depletion_node, b.first_depletion_at_ns,
                  b.operational_duration_ns, b.tx_until_depletion,
                  b.rx_until_depletion, b.forwarded_until_depletion,
                  b.control_tx_until_depletion, b.control_rx_until_depletion,
                  b.drop_energy_until_depletion, b.drop_route_until_depletion,
                  b.initial_energy_uj, b.consumed_until_depletion_uj,
                  b.remaining_until_depletion_uj,
                  b.minimum_remaining_until_depletion_uj,
                  b.energy_per_success_until_depletion_uj,
                  b.route_switches_until_depletion,
                  b.recovered_after_failure, b.recovery_probes,
                  b.recovery_time_ns, b.routes_after_recovery,
                  b.final_control_tx, b.final_control_rx,
                  b.final_route_switches, b.final_drop_offline);
}

const char* policy_name(uim_s3::RoutePolicy policy) {
  return policy == uim_s3::RoutePolicy::SHORTEST ? "SHORTEST" : "ENERGY_AWARE";
}

void print(const Result& r) {
  std::cout << "{\"policy\":\"" << policy_name(r.policy)
            << "\",\"initial_discovery_control_tx\":"
            << r.discovery_control_tx << ",\"initial_discovery_control_rx\":"
            << r.discovery_control_rx << ",\"first_hop\":" << r.first_hop
            << ",\"attempts_until_first_depletion\":"
            << r.attempts_until_depletion << ",\"delivered_until_first_depletion\":"
            << r.delivered_until_depletion << ",\"delivery_rate_percent\":"
            << (r.attempts_until_depletion
                    ? r.delivered_until_depletion * 100 /
                          r.attempts_until_depletion
                    : 0)
            << ",\"first_depletion_node\":" << r.first_depletion_node
            << ",\"first_depletion_at_ns\":" << r.first_depletion_at_ns
            << ",\"operational_duration_after_discovery_ns\":"
            << r.operational_duration_ns
            << ",\"tx_until_depletion\":" << r.tx_until_depletion
            << ",\"rx_until_depletion\":" << r.rx_until_depletion
            << ",\"forwarded_until_depletion\":"
            << r.forwarded_until_depletion
            << ",\"control_tx_until_depletion\":"
            << r.control_tx_until_depletion
            << ",\"control_rx_until_depletion\":"
            << r.control_rx_until_depletion
            << ",\"drop_energy_until_depletion\":"
            << r.drop_energy_until_depletion
            << ",\"drop_route_until_depletion\":"
            << r.drop_route_until_depletion
            << ",\"initial_energy_uj\":" << r.initial_energy_uj
            << ",\"consumed_energy_until_depletion_uj\":"
            << r.consumed_until_depletion_uj
            << ",\"remaining_energy_at_depletion_uj\":"
            << r.remaining_until_depletion_uj
            << ",\"minimum_node_energy_at_depletion_uj\":"
            << r.minimum_remaining_until_depletion_uj
            << ",\"energy_per_success_uj\":"
            << r.energy_per_success_until_depletion_uj
            << ",\"route_switches_until_depletion\":"
            << r.route_switches_until_depletion
            << ",\"recovery_after_depleted_node_disabled\":"
            << (r.recovered_after_failure ? "true" : "false")
            << ",\"recovery_probe_count\":" << r.recovery_probes
            << ",\"recovery_time_after_offline_ns\":" << r.recovery_time_ns
            << ",\"routes_after_recovery\":" << r.routes_after_recovery
            << ",\"final_control_tx\":" << r.final_control_tx
            << ",\"final_control_rx\":" << r.final_control_rx
            << ",\"final_route_switches\":" << r.final_route_switches
            << ",\"offline_drops_after_depletion\":" << r.final_drop_offline
            << ",\"physical_pair_connectivity_expected_after_single_failure\":"
            << (r.physical_pair_connectivity_expected ? "true" : "false") << "}";
}
}  // namespace

int main() {
  try {
    const auto shortest = run(uim_s3::RoutePolicy::SHORTEST);
    const auto energy_aware = run(uim_s3::RoutePolicy::ENERGY_AWARE);
    const auto shortest_replay = run(uim_s3::RoutePolicy::SHORTEST);
    const auto energy_aware_replay = run(uim_s3::RoutePolicy::ENERGY_AWARE);
    if (!same(shortest, shortest_replay) ||
        !same(energy_aware, energy_aware_replay) ||
        shortest.discovery_control_tx != energy_aware.discovery_control_tx ||
        shortest.discovery_control_rx != energy_aware.discovery_control_rx ||
        shortest.initial_energy_uj != energy_aware.initial_energy_uj ||
        shortest.first_hop != 2 || energy_aware.first_hop != 100 ||
        !shortest.first_depletion_node || !energy_aware.first_depletion_node ||
        !shortest.recovered_after_failure ||
        !energy_aware.recovered_after_failure ||
        !shortest.recovery_time_ns || !energy_aware.recovery_time_ns)
      return 1;
    std::cout << "{\"experiment\":\"100-node-routing-lifetime\","
                 "\"topology\":\"ring\",\"load\":{\"source\":1,"
                 "\"destination\":51,\"interval_ns\":500,\"ttl_hops\":50},"
                 "\"energy_model\":{\"normal_initial_uj\":20000,"
                 "\"node2_initial_uj\":15000,\"tx_uj\":100,"
                 "\"rx_uj\":50,\"sample_uj\":25,\"idle_uw\":0},"
                 "\"initial_control_counts_match\":true,"
                 "\"deterministic_replay\":true,"
                 "\"stopping_condition\":\"first_device_energy_reaches_zero\","
                 "\"shortest\":";
    print(shortest);
    std::cout << ",\"energy_aware\":";
    print(energy_aware);
    std::cout << "}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
