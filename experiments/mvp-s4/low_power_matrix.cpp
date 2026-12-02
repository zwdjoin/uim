#include "../mvp-s3/mesh.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace {
constexpr std::uint64_t kNodeCount = 100;
constexpr std::uint64_t kSource = 1;
constexpr std::uint64_t kDestination = 51;
constexpr std::uint64_t kRandomSeed = 0x5a17c0deULL;
constexpr std::uint64_t kEnergySleepNode = 2;
constexpr std::uint64_t kFailureSource = 1;
constexpr std::uint64_t kFailureDestination = 51;
constexpr std::uint64_t kInitialDiscoveryEndNs = 1000;
constexpr std::uint64_t kLoadStartNs = 1020;
constexpr std::uint64_t kLoadIntervalNs = 500;
constexpr std::uint64_t kDefaultMessageCount = 100;
constexpr std::uint64_t kMaximumMessageCount = 10000;
constexpr std::uint64_t kCompletionWindowNs = 200;
constexpr std::uint64_t kSleepDurationNs = 20000;
constexpr std::uint64_t kRecoveryProbes = 5;
constexpr std::uint64_t kRecoveryProbeIntervalNs = 500;
constexpr std::uint64_t kRecoveryWindowNs = 400;

enum class Topology { CHAIN, RING, GRID, RANDOM_CONNECTED, REDUNDANT };

struct Distribution {
  std::uint64_t minimum = 0;
  std::uint64_t p10 = 0;
  std::uint64_t median = 0;
  std::uint64_t p90 = 0;
  std::uint64_t maximum = 0;
  std::uint64_t mean = 0;
  std::uint64_t zero_nodes = 0;
};

struct Result {
  Topology topology = Topology::CHAIN;
  uim_s3::RoutePolicy policy = uim_s3::RoutePolicy::SHORTEST;
  bool coordinated_sleep = false;
  std::uint64_t first_hop = 0;
  std::uint64_t initial_energy_uj = 0;
  std::uint64_t remaining_energy_uj = 0;
  std::uint64_t consumed_energy_uj = 0;
  std::uint64_t setup_energy_uj = 0;
  std::uint64_t sleep_coordination_energy_uj = 0;
  std::uint64_t load_energy_uj = 0;
  std::uint64_t tx_energy_uj = 0;
  std::uint64_t rx_energy_uj = 0;
  std::uint64_t sample_energy_uj = 0;
  std::uint64_t idle_energy_uj = 0;
  std::uint64_t sleep_energy_uj = 0;
  std::uint64_t minimum_node_energy_uj = 0;
  Distribution distribution;
  std::uint64_t attempted = 0;
  std::uint64_t delivered = 0;
  std::uint64_t tx = 0;
  std::uint64_t rx = 0;
  std::uint64_t forwarded = 0;
  std::uint64_t delivered_hop_count = 0;
  std::uint64_t control_tx = 0;
  std::uint64_t control_rx = 0;
  std::uint64_t drop_link = 0;
  std::uint64_t drop_capacity = 0;
  std::uint64_t duplicate = 0;
  std::uint64_t drop_offline = 0;
  std::uint64_t drop_ttl = 0;
  std::uint64_t sleep_control_tx = 0;
  std::uint64_t sleep_control_rx = 0;
  std::uint64_t drop_energy = 0;
  std::uint64_t drop_route = 0;
  std::uint64_t drop_sleep = 0;
  std::uint64_t route_switches = 0;
  std::uint64_t sleep_requests = 0;
  std::uint64_t sleep_approvals = 0;
  std::uint64_t sleep_vetoes = 0;
  std::uint64_t sleep_commits = 0;
  std::uint64_t sleep_wakeups = 0;
  std::uint64_t requested_sleep_duration_ns = 0;
  std::uint64_t committed_sleep_duration_ns = 0;
  std::uint64_t node2_energy_at_load_start_uj = 0;
  std::uint64_t depleted_nodes_at_load_start = 0;
  bool node2_sleeping_at_load_start = false;
  std::uint64_t first_depletion_observed_ns = 0;
  std::uint64_t failure_target = 0;
  std::uint64_t failure_target_energy_uj = 0;
  bool failure_injected = false;
  std::uint64_t recovery_probes = 0;
  std::uint64_t recovery_time_ns = 0;
  std::uint64_t recovery_delivered = 0;
  std::uint64_t recovery_energy_consumed_uj = 0;
  std::uint64_t recovery_control_tx = 0;
  std::uint64_t recovery_control_rx = 0;
  bool recovered_after_relay_failure = false;
};

const char* topology_name(Topology value) {
  switch (value) {
    case Topology::CHAIN: return "chain";
    case Topology::RING: return "ring";
    case Topology::GRID: return "grid_10x10";
    case Topology::RANDOM_CONNECTED: return "random_connected_seed_1511506142";
    case Topology::REDUNDANT: return "redundant_chorded_ring";
  }
  return "unknown";
}

const char* policy_name(uim_s3::RoutePolicy value) {
  return value == uim_s3::RoutePolicy::SHORTEST ? "shortest" : "energy_aware";
}

uim_energy::Config energy_config(std::uint64_t initial) {
  uim_energy::Config value;
  value.initial_uj = initial;
  value.tx_uj = 100;
  value.rx_uj = 50;
  value.sample_uj = 25;
  value.idle_uw = 0;
  value.sleep_uw = 1000000;
  return value;
}

void make_config(uim_s3::Mesh::Config& config,
                 uim_s3::RoutePolicy policy) {
  config = uim_s3::Mesh::Config{100, 99, energy_config(20000)};
  config.routing.policy = policy;
  config.routing.low_energy_threshold_uj = 18000;
  config.routing.low_energy_penalty = 10000000;
  config.routing.forward_energy_weight = 1000;
  config.routing.route_lease_ns = 1000000000;
  config.routing.discovery_backoff_ns = 50;
  config.sleep_prepare_timeout_ns = 20;
}

void add_edge(uim_s3::Mesh& mesh, std::set<std::pair<std::uint64_t,
                                                    std::uint64_t>>& edges,
              std::uint64_t a, std::uint64_t b) {
  if (a == b) return;
  const auto key = std::minmax(a, b);
  if (!edges.insert(key).second) return;
  if (mesh.set_link(a, b, true, 0) != uim_s3::Status::OK)
    throw std::runtime_error("failed to add topology link");
}

void configure_topology(uim_s3::Mesh& mesh, Topology topology) {
  std::set<std::pair<std::uint64_t, std::uint64_t>> edges;
  if (topology == Topology::CHAIN || topology == Topology::RING ||
      topology == Topology::RANDOM_CONNECTED) {
    for (std::uint64_t id = 1; id < kNodeCount; ++id)
      add_edge(mesh, edges, id, id + 1);
  }
  if (topology == Topology::RING || topology == Topology::REDUNDANT ||
      topology == Topology::RANDOM_CONNECTED)
    add_edge(mesh, edges, 1, kNodeCount);
  if (topology == Topology::GRID) {
    for (std::uint64_t row = 0; row < 10; ++row) {
      for (std::uint64_t column = 0; column < 10; ++column) {
        const auto id = row * 10 + column + 1;
        if (column < 9) add_edge(mesh, edges, id, id + 1);
        if (row < 9) add_edge(mesh, edges, id, id + 10);
      }
    }
  }
  if (topology == Topology::REDUNDANT) {
    for (std::uint64_t id = 1; id <= 50; ++id)
      add_edge(mesh, edges, id, id + 50);
    for (std::uint64_t id = 1; id <= 90; id += 10)
      add_edge(mesh, edges, id, id + 11);
  }
  if (topology == Topology::RANDOM_CONNECTED) {
    std::uint64_t state = kRandomSeed;
    std::uint64_t added = 0;
    while (added < 90) {
      state = state * 6364136223846793005ULL + 1442695040888963407ULL;
      const auto a = state % kNodeCount + 1;
      state = state * 6364136223846793005ULL + 1442695040888963407ULL;
      const auto b = state % kNodeCount + 1;
      if (a == b || edges.count(std::minmax(a, b))) continue;
      add_edge(mesh, edges, a, b);
      ++added;
    }
  }
}

Distribution summarize(std::vector<std::uint64_t> values) {
  if (values.empty()) throw std::runtime_error("empty energy distribution");
  std::sort(values.begin(), values.end());
  Distribution out;
  out.minimum = values.front();
  out.p10 = values[(values.size() - 1) * 10 / 100];
  out.median = values[(values.size() - 1) / 2];
  out.p90 = values[(values.size() - 1) * 90 / 100];
  out.maximum = values.back();
  std::uint64_t total = 0;
  for (const auto value : values) {
    total += value;
    if (!value) ++out.zero_nodes;
  }
  out.mean = total / values.size();
  return out;
}

std::uint64_t first_empty_node(const uim_s3::Mesh& mesh) {
  for (std::uint64_t id = 1; id <= kNodeCount; ++id)
    if (!mesh.energy(id).remaining_uj) return id;
  return 0;
}

std::uint64_t choose_healthy_relay(const uim_s3::Mesh& mesh,
                                   std::uint64_t now) {
  const auto routes = mesh.routes(kFailureSource, kFailureDestination, now);
  for (const auto& route : routes) {
    if (route.path.size() < 3) continue;
    for (std::size_t index = 1; index + 1 < route.path.size(); ++index) {
      const auto id = route.path[index];
      if (mesh.energy(id).remaining_uj > 0 && !mesh.is_sleeping(id)) return id;
    }
  }
  return 0;
}

Result run(Topology topology, uim_s3::RoutePolicy policy, bool sleep,
           std::uint64_t message_count) {
  uim_s3::Mesh::Config config;
  make_config(config, policy);
  uim_s3::Mesh mesh(config);
  for (std::uint64_t id = 1; id <= kNodeCount; ++id) {
    const auto initial = id == kEnergySleepNode ? 15000 : 20000;
    if (mesh.add_node(id, {{0, 25000}, {1000, 25100}},
                      energy_config(initial)) != uim_s3::Status::OK)
      throw std::runtime_error("failed to add node");
  }
  configure_topology(mesh, topology);
  for (std::uint64_t id = 1; id <= kNodeCount; ++id)
    if (mesh.hello(id, 0) != uim_s3::Status::OK)
      throw std::runtime_error("failed to enqueue hello");
  if (mesh.run_until(1) != uim_s3::Status::OK)
    throw std::runtime_error("neighbor discovery failed");

  if (mesh.discover_route(kSource, kDestination, 100, 2) !=
      uim_s3::Status::OK)
    throw std::runtime_error("source route discovery failed");
  const auto voters = mesh.neighbors(kEnergySleepNode);
  for (const auto voter : voters) {
    for (const auto destination : {std::uint64_t{1}, kDestination}) {
      if (voter == destination) continue;
      if (mesh.discover_route(voter, destination, 100, 2) !=
          uim_s3::Status::OK)
        throw std::runtime_error("neighbor route discovery failed");
    }
  }
  if (mesh.run_until(kInitialDiscoveryEndNs) != uim_s3::Status::OK ||
      mesh.routes(kSource, kDestination, kInitialDiscoveryEndNs).empty())
    throw std::runtime_error("initial routes did not converge");
  const auto after_discovery = mesh.energy_totals();
  const auto discovery_stats = mesh.stats();

  if (sleep) {
    if (mesh.request_coordinated_sleep(kEnergySleepNode,
                                       kInitialDiscoveryEndNs + 1,
                                       kSleepDurationNs) != uim_s3::Status::OK ||
        mesh.run_until(kInitialDiscoveryEndNs + 20) != uim_s3::Status::OK)
      throw std::runtime_error("coordinated sleep failed");
  }

  const auto before_load_energy = mesh.energy_totals();
  const auto before_load_stats = mesh.stats();
  const auto before_load_deliveries = mesh.deliveries(kDestination).size();
  const auto node2_at_load = mesh.energy(kEnergySleepNode);
  if (!node2_at_load.remaining_uj)
    throw std::runtime_error("sleep candidate depleted before load began");
  std::uint64_t depleted_nodes_at_load_start = 0;
  for (std::uint64_t id = 1; id <= kNodeCount; ++id)
    if (!mesh.energy(id).remaining_uj) ++depleted_nodes_at_load_start;
  if (depleted_nodes_at_load_start)
    throw std::runtime_error("a device depleted before fixed load began");

  Result result;
  result.topology = topology;
  result.policy = policy;
  result.coordinated_sleep = sleep;
  result.requested_sleep_duration_ns = sleep ? kSleepDurationNs : 0;
  result.node2_energy_at_load_start_uj = node2_at_load.remaining_uj;
  result.depleted_nodes_at_load_start = depleted_nodes_at_load_start;
  result.node2_sleeping_at_load_start = mesh.is_sleeping(kEnergySleepNode);
  result.setup_energy_uj = after_discovery.consumed_uj();
  result.sleep_coordination_energy_uj =
      before_load_energy.consumed_uj() - after_discovery.consumed_uj();
  const auto initial_energy = mesh.energy_totals().initial_uj;
  result.initial_energy_uj = initial_energy;
  const auto load_end = kLoadStartNs +
      (message_count - 1) * kLoadIntervalNs + kCompletionWindowNs;
  for (std::uint64_t index = 0; index < message_count; ++index) {
    const auto at = kLoadStartNs + index * kLoadIntervalNs;
    if (mesh.send_autonomous_sample(kSource, kDestination, 100, at) !=
        uim_s3::Status::OK)
      throw std::runtime_error("failed to enqueue load message");
    ++result.attempted;
    if (mesh.run_until(at) != uim_s3::Status::OK)
      throw std::runtime_error("failed to begin load message");
    if (index == 0)
      result.first_hop = mesh.selected_next_hop(kSource, kDestination);
    if (mesh.run_until(at + kCompletionWindowNs) != uim_s3::Status::OK)
      throw std::runtime_error("failed to process load message");
    if (!result.first_depletion_observed_ns && first_empty_node(mesh))
      result.first_depletion_observed_ns = at + kCompletionWindowNs;
  }
  if (mesh.now() < load_end && mesh.run_until(load_end) != uim_s3::Status::OK)
    throw std::runtime_error("failed to finish fixed load interval");

  const auto load_stats = mesh.stats();
  const auto load_totals = mesh.energy_totals();
  const auto before_failure = mesh.deliveries(kDestination).size();
  const auto failure_target = choose_healthy_relay(mesh, mesh.now());
  const auto offline_at = mesh.now() + 1;
  if (failure_target) {
    result.failure_target_energy_uj = mesh.energy(failure_target).remaining_uj;
    if (mesh.set_online(failure_target, false, offline_at) !=
            uim_s3::Status::OK ||
        mesh.run_until(offline_at) != uim_s3::Status::OK)
      throw std::runtime_error("failed to inject healthy relay failure");
    result.failure_injected = true;
    result.failure_target = failure_target;
    const auto recovery_start = mesh.now() + 1;
    for (std::uint64_t probe = 0; probe < kRecoveryProbes; ++probe) {
      const auto at = recovery_start + probe * kRecoveryProbeIntervalNs;
      if (mesh.send_autonomous_sample(kSource, kDestination, 100, at) !=
          uim_s3::Status::OK)
        throw std::runtime_error("failed to enqueue recovery probe");
      const auto end = at + kRecoveryWindowNs;
      if (mesh.run_until(end) != uim_s3::Status::OK)
        throw std::runtime_error("recovery probe failed");
      if (mesh.deliveries(kDestination).size() > before_failure) {
        result.recovered_after_relay_failure = true;
        result.recovery_probes = probe + 1;
        result.recovery_time_ns = mesh.now() - offline_at;
      }
      if (result.recovered_after_relay_failure) break;
      result.recovery_probes = probe + 1;
    }
  }

  result.delivered = before_failure - before_load_deliveries;
  result.tx = load_stats.tx - before_load_stats.tx;
  result.rx = load_stats.rx - before_load_stats.rx;
  result.forwarded = load_stats.forwarded - before_load_stats.forwarded;
  result.delivered_hop_count = load_stats.delivered_hop_count -
                               before_load_stats.delivered_hop_count;
  result.control_tx = load_stats.control_tx - before_load_stats.control_tx;
  result.control_rx = load_stats.control_rx - before_load_stats.control_rx;
  result.drop_link = load_stats.drop_link - before_load_stats.drop_link;
  result.drop_capacity = load_stats.drop_capacity - before_load_stats.drop_capacity;
  result.duplicate = load_stats.duplicate - before_load_stats.duplicate;
  result.drop_offline = load_stats.drop_offline - before_load_stats.drop_offline;
  result.drop_ttl = load_stats.drop_ttl - before_load_stats.drop_ttl;
  result.drop_energy = load_stats.drop_energy - before_load_stats.drop_energy;
  result.drop_route = load_stats.drop_route - before_load_stats.drop_route;
  result.drop_sleep = load_stats.drop_sleep - before_load_stats.drop_sleep;
  result.route_switches = load_stats.route_switches - before_load_stats.route_switches;
  result.sleep_control_tx = before_load_stats.control_tx - discovery_stats.control_tx;
  result.sleep_control_rx = before_load_stats.control_rx - discovery_stats.control_rx;
  result.sleep_requests = before_load_stats.sleep_requests - discovery_stats.sleep_requests;
  result.sleep_approvals = before_load_stats.sleep_approvals - discovery_stats.sleep_approvals;
  result.sleep_vetoes = before_load_stats.sleep_vetoes - discovery_stats.sleep_vetoes;
  result.sleep_commits = before_load_stats.sleep_commits - discovery_stats.sleep_commits;
  result.sleep_wakeups = load_stats.sleep_wakeups - before_load_stats.sleep_wakeups;
  result.committed_sleep_duration_ns =
      result.sleep_commits * kSleepDurationNs;
  result.remaining_energy_uj = load_totals.remaining_uj;
  result.consumed_energy_uj = load_totals.consumed_uj();
  result.load_energy_uj = load_totals.consumed_uj() -
                          before_load_energy.consumed_uj();
  result.tx_energy_uj = load_totals.tx_uj - before_load_energy.tx_uj;
  result.rx_energy_uj = load_totals.rx_uj - before_load_energy.rx_uj;
  result.sample_energy_uj = load_totals.sample_uj - before_load_energy.sample_uj;
  result.idle_energy_uj = load_totals.idle_uj - before_load_energy.idle_uj;
  result.sleep_energy_uj = load_totals.sleep_uj - before_load_energy.sleep_uj;
  result.minimum_node_energy_uj = UINT64_MAX;
  std::vector<std::uint64_t> balances;
  balances.reserve(kNodeCount);
  for (std::uint64_t id = 1; id <= kNodeCount; ++id) {
    const auto balance = mesh.energy(id).remaining_uj;
    balances.push_back(balance);
    result.minimum_node_energy_uj = std::min(result.minimum_node_energy_uj,
                                             balance);
  }
  result.distribution = summarize(std::move(balances));
  if (result.attempted != message_count || result.delivered > result.attempted ||
      result.delivered_hop_count > result.delivered * (kNodeCount - 1))
    throw std::runtime_error("load metric invariant failed");
  if (!result.first_depletion_observed_ns && result.distribution.zero_nodes)
    throw std::runtime_error("energy depletion was not observed in fixed load");
  const auto phased_energy = result.setup_energy_uj +
      result.sleep_coordination_energy_uj + result.load_energy_uj;
  const auto categorized_load_energy = result.tx_energy_uj + result.rx_energy_uj +
      result.sample_energy_uj + result.idle_energy_uj + result.sleep_energy_uj;
  if (phased_energy != result.consumed_energy_uj ||
      categorized_load_energy != result.load_energy_uj)
    throw std::runtime_error("energy accounting phases do not close");
  if (!sleep && (result.sleep_requests || result.sleep_approvals ||
      result.sleep_vetoes || result.sleep_commits || result.sleep_wakeups ||
      result.sleep_control_tx || result.sleep_control_rx ||
      result.sleep_energy_uj || result.committed_sleep_duration_ns))
    throw std::runtime_error("sleep metrics present in a no-sleep scenario");
  const auto final_stats = mesh.stats();
  const auto final_totals = mesh.energy_totals();
  result.recovery_delivered = mesh.deliveries(kDestination).size() - before_failure;
  result.recovery_energy_consumed_uj = final_totals.consumed_uj() - load_totals.consumed_uj();
  result.recovery_control_tx = final_stats.control_tx - load_stats.control_tx;
  result.recovery_control_rx = final_stats.control_rx - load_stats.control_rx;
  return result;
}

std::string serialize(const Result& r) {
  std::ostringstream out;
  out << "{\"topology\":\"" << topology_name(r.topology)
      << "\",\"policy\":\"" << policy_name(r.policy)
      << "\",\"sleep_enabled\":" << (r.coordinated_sleep ? "true" : "false")
      << ",\"first_hop\":" << r.first_hop
      << ",\"initial_energy_uj\":" << r.initial_energy_uj
      << ",\"remaining_energy_uj\":" << r.remaining_energy_uj
      << ",\"consumed_energy_uj\":" << r.consumed_energy_uj
      << ",\"setup_energy_uj\":" << r.setup_energy_uj
      << ",\"sleep_coordination_energy_uj\":"
      << r.sleep_coordination_energy_uj
      << ",\"load_energy_uj\":" << r.load_energy_uj
      << ",\"load_energy_breakdown_uj\":{\"tx\":" << r.tx_energy_uj
      << ",\"rx\":" << r.rx_energy_uj
      << ",\"sample\":" << r.sample_energy_uj
      << ",\"idle\":" << r.idle_energy_uj
      << ",\"sleep\":" << r.sleep_energy_uj << "}"
      << ",\"min_node_energy_uj\":" << r.minimum_node_energy_uj
      << ",\"energy_distribution\":{\"min\":" << r.distribution.minimum
      << ",\"p10\":" << r.distribution.p10
      << ",\"median\":" << r.distribution.median
      << ",\"p90\":" << r.distribution.p90
      << ",\"max\":" << r.distribution.maximum
      << ",\"mean\":" << r.distribution.mean
      << ",\"zero_nodes\":" << r.distribution.zero_nodes << "}"
      << ",\"attempted\":" << r.attempted
      << ",\"delivered\":" << r.delivered
      << ",\"delivery_rate_per_mille\":"
      << (r.attempted ? r.delivered * 1000 / r.attempted : 0)
      << ",\"tx\":" << r.tx << ",\"rx\":" << r.rx
      << ",\"forwarded\":" << r.forwarded
      << ",\"delivered_hop_count\":" << r.delivered_hop_count
      << ",\"average_hops_per_delivery_milli\":"
      << (r.delivered ? r.delivered_hop_count * 1000 / r.delivered : 0)
      << ",\"control_tx\":" << r.control_tx
      << ",\"control_rx\":" << r.control_rx
      << ",\"drop_link\":" << r.drop_link
      << ",\"drop_capacity\":" << r.drop_capacity
      << ",\"duplicate\":" << r.duplicate
      << ",\"drop_offline\":" << r.drop_offline
      << ",\"drop_ttl\":" << r.drop_ttl
      << ",\"sleep_control_tx\":" << r.sleep_control_tx
      << ",\"sleep_control_rx\":" << r.sleep_control_rx
      << ",\"drop_energy\":" << r.drop_energy
      << ",\"drop_route\":" << r.drop_route
      << ",\"drop_sleep\":" << r.drop_sleep
      << ",\"route_switches\":" << r.route_switches
      << ",\"sleep_requests\":" << r.sleep_requests
      << ",\"sleep_approvals\":" << r.sleep_approvals
      << ",\"sleep_vetoes\":" << r.sleep_vetoes
      << ",\"sleep_commits\":" << r.sleep_commits
      << ",\"sleep_wakeups\":" << r.sleep_wakeups
      << ",\"requested_sleep_duration_ns\":" << r.requested_sleep_duration_ns
      << ",\"committed_sleep_duration_ns\":" << r.committed_sleep_duration_ns
      << ",\"node2_energy_at_load_start_uj\":"
      << r.node2_energy_at_load_start_uj
      << ",\"depleted_nodes_at_load_start\":"
      << r.depleted_nodes_at_load_start
      << ",\"node2_sleeping_at_load_start\":"
      << (r.node2_sleeping_at_load_start ? "true" : "false")
      << ",\"first_depletion_observed_ns\":" << r.first_depletion_observed_ns
      << ",\"failure_injected\":" << (r.failure_injected ? "true" : "false")
      << ",\"failure_target\":" << r.failure_target
      << ",\"failure_target_energy_uj\":" << r.failure_target_energy_uj
      << ",\"recovered_after_relay_failure\":"
      << (r.recovered_after_relay_failure ? "true" : "false")
      << ",\"recovery_probes\":" << r.recovery_probes
      << ",\"recovery_delivered\":" << r.recovery_delivered
      << ",\"recovery_energy_consumed_uj\":" << r.recovery_energy_consumed_uj
      << ",\"recovery_control_tx\":" << r.recovery_control_tx
      << ",\"recovery_control_rx\":" << r.recovery_control_rx
      << ",\"recovery_window_upper_bound_ns\":" << r.recovery_time_ns << "}";
  return out.str();
}


}  // namespace

int main(int argc, char** argv) {
  try {
    std::uint64_t message_count = kDefaultMessageCount;
    if (argc == 3 && std::string(argv[1]) == "--messages") {
      const std::string value(argv[2]);
      const auto parsed = std::from_chars(value.data(), value.data() + value.size(),
                                          message_count);
      if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size())
        throw std::runtime_error("--messages must be a positive integer");
      if (!message_count || message_count > kMaximumMessageCount)
        throw std::runtime_error("--messages must be between 1 and 10000");
    } else if (argc != 1) {
      throw std::runtime_error("usage: uim-s4-low-power-matrix [--messages N]");
    }
    const std::vector<Topology> topologies={Topology::CHAIN,Topology::RING,
      Topology::GRID,Topology::RANDOM_CONNECTED,Topology::REDUNDANT};
    const std::vector<uim_s3::RoutePolicy> policies={
      uim_s3::RoutePolicy::SHORTEST,uim_s3::RoutePolicy::ENERGY_AWARE};
    std::vector<std::string> output;
    for(const auto topology:topologies){
      for(const auto policy:policies){
        for(const bool sleep:{false,true}){
          const auto first=run(topology,policy,sleep,message_count);
          const auto replay=run(topology,policy,sleep,message_count);
          if(serialize(first)!=serialize(replay))
            throw std::runtime_error("matrix replay mismatch");
          if(topology==Topology::RING&&sleep&&first.sleep_commits!=1)
            throw std::runtime_error("ring backup relay sleep was not approved");
          if(topology==Topology::CHAIN&&sleep&&first.sleep_commits!=0)
            throw std::runtime_error("chain relay slept without a backup path");
          output.push_back(serialize(first));
        }
      }
    }
    std::cout<<"{\"nodes\":100,\"seed\":"<<kRandomSeed
             <<",\"energy_config\":{\"node2_initial_uj\":15000"
             <<",\"other_node_initial_uj\":20000,\"tx_uj\":100"
             <<",\"rx_uj\":50,\"sample_uj\":25,\"sleep_uw\":1000000}"
             <<",\"load\":{\"start_ns\":"<<kLoadStartNs
             <<",\"source\":"<<kSource<<",\"destination\":"
             <<kDestination<<",\"messages\":"<<message_count
             <<",\"interval_ns\":"<<kLoadIntervalNs
             <<",\"ttl_hops\":100"
             <<",\"horizon_end_ns\":"<<kLoadStartNs+(message_count-1)*kLoadIntervalNs+kCompletionWindowNs
             <<"},\"results\":[";
    for(std::size_t i=0;i<output.size();++i){if(i)std::cout<<',';std::cout<<output[i];}
    std::cout<<"]}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr<<"low power matrix failed: "<<error.what()<<'\n';
    return 1;
  }
}
