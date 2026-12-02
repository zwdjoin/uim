#include "../mvp-s3/mesh.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <cstdint>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
using uim_s3::Mesh;
using uim_s3::Status;
using Tick = std::uint64_t;

constexpr Tick kNodeCount = 100;
constexpr Tick kBridgeLeft = 50;
constexpr Tick kBridgeRight = 51;
constexpr Tick kCut = 350;
constexpr Tick kHeal = 2800;
constexpr Tick kRouteLease = 1000;
constexpr Tick kSleeper = 49;
constexpr Tick kSleepStart = 400;
constexpr Tick kWake = 1950;
constexpr Tick kPartitionProbe = 1400;
constexpr Tick kRecoveryWindow = 300;
constexpr Tick kFullCut = 1000;
constexpr Tick kBackupLeft = 45;
constexpr Tick kBackupRight = 56;

struct Flow {
  Tick source;
  Tick destination;
};
using Flows = std::array<Flow, 4>;
using InboxSizes = std::array<std::size_t, 4>;

void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void check(Status status, const char* message) {
  require(status == Status::OK, message);
}

void send(Mesh& mesh, Flow flow, Tick at) {
  check(mesh.send_autonomous_sample(flow.source, flow.destination, 100, at),
        "could not enqueue autonomous sample");
}

void advance(Mesh& mesh, Tick to) {
  check(mesh.run_until(to), "could not advance experiment");
}

InboxSizes inbox_sizes(const Mesh& mesh, const Flows& flows) {
  InboxSizes sizes{};
  for (std::size_t i = 0; i < flows.size(); ++i)
    sizes[i] = mesh.deliveries(flows[i].destination).size();
  return sizes;
}

void record_deliveries(std::ostream& out, const Mesh& mesh,
                       const Flows& flows, const InboxSizes& before,
                       const InboxSizes& expected,
                       Tick first_sample, Tick last_sample) {
  out << "\"deliveries\":[";
  bool first = true;
  for (std::size_t i = 0; i < flows.size(); ++i) {
    const auto flow = flows[i];
    const auto& inbox = mesh.deliveries(flow.destination);
    require(inbox.size() == before[i] + expected[i], "unexpected delivery count");
    for (std::size_t j = before[i]; j < inbox.size(); ++j) {
      const auto& sample = inbox[j];
      require(sample.origin == flow.source && sample.destination == flow.destination,
              "unexpected delivery endpoints");
      require(sample.time_ns >= first_sample && sample.time_ns <= last_sample,
              "unexpected sample time or stale delivery");
      if (!first) out << ',';
      first = false;
      out << "{\"source\":" << sample.origin << ",\"destination\":" << sample.destination
          << ",\"sequence\":" << sample.sequence << ",\"sample_ns\":" << sample.time_ns
          << ",\"temperature_mdegc\":" << sample.temperature_mdegc << '}';
    }
  }
  out << ']';
}

struct Counters {
  uim_s3::Stats stats;
  uim_s3::EnergyTotals energy;
};

Counters counters(const Mesh& mesh) {
  return {mesh.stats(), mesh.energy_totals()};
}

void record_cost(std::ostream& out, const Counters& before, const Mesh& mesh) {
  const auto after = counters(mesh);
  const auto spent = after.energy.consumed_uj() - before.energy.consumed_uj();
  const auto tx = after.energy.tx_uj - before.energy.tx_uj;
  const auto rx = after.energy.rx_uj - before.energy.rx_uj;
  const auto sample = after.energy.sample_uj - before.energy.sample_uj;
  const auto idle = after.energy.idle_uj - before.energy.idle_uj;
  const auto sleep = after.energy.sleep_uj - before.energy.sleep_uj;
  require(spent == tx + rx + sample + idle + sleep, "energy ledger did not balance");
  require(after.energy.denied == before.energy.denied, "unexpected energy denial");
  require(after.stats.route_buffer_overflow == before.stats.route_buffer_overflow,
          "pending sample capacity exceeded");
  out << ",\"route_control_tx\":" << after.stats.control_tx - before.stats.control_tx
      << ",\"route_control_rx\":" << after.stats.control_rx - before.stats.control_rx
      << ",\"route_updates\":" << after.stats.route_updates - before.stats.route_updates
      << ",\"capacity_drops\":" << after.stats.drop_capacity - before.stats.drop_capacity
      << ",\"link_drops\":" << after.stats.drop_link - before.stats.drop_link
      << ",\"expired_samples\":" << after.stats.route_buffer_expired - before.stats.route_buffer_expired
      << ",\"energy_uj\":{\"total\":" << spent << ",\"tx\":" << tx
      << ",\"rx\":" << rx << ",\"sample\":" << sample << ",\"idle\":" << idle
      << ",\"sleep\":" << sleep << '}';
}

bool uses_backup(const Mesh& mesh, Flow flow) {
  const bool left_to_right = flow.source == kBridgeLeft;
  const std::array<Tick, 2> crossing = left_to_right
      ? std::array<Tick, 2>{kBackupLeft, kBackupRight}
      : std::array<Tick, 2>{kBackupRight, kBackupLeft};
  const auto routes = mesh.routes(flow.source, flow.destination, mesh.now());
  return std::any_of(routes.begin(), routes.end(), [&](const auto& route) {
    return std::search(route.path.begin(), route.path.end(), crossing.begin(),
                       crossing.end()) != route.path.end();
  });
}

void fail_over(std::ostream& out, Mesh& mesh, const Flows& flows) {
  for (const auto flow : {flows[2], flows[3]})
    require(mesh.selected_next_hop(flow.source, flow.destination) == flow.destination,
            "direct primary bridge was not used");
  const auto before = counters(mesh);
  const auto inbox = inbox_sizes(mesh, flows);
  check(mesh.set_link(kBridgeLeft, kBridgeRight, false, kCut), "could not cut primary bridge");
  for (const auto flow : {flows[2], flows[3]}) send(mesh, flow, kCut + 1);
  constexpr Tick probe = kCut + 250;
  advance(mesh, probe - 1);
  require(mesh.stats().drop_link - before.stats.drop_link == 2,
          "warm primary routes did not both hit the cut");
  require(inbox_sizes(mesh, flows) == inbox, "failed probes unexpectedly arrived");
  for (const auto flow : {flows[2], flows[3]}) send(mesh, flow, probe);
  advance(mesh, kFullCut - 1);
  require(uses_backup(mesh, flows[2]) && uses_backup(mesh, flows[3]),
          "autonomous routes did not learn the backup bridge");
  out << "},\"backup_bridge\":{\"primary_cut_ns\":" << kCut
      << ",\"probe_ns\":" << probe << ",\"attempted\":4,";
  record_deliveries(out, mesh, flows, inbox, {0, 0, 1, 1}, probe, kFullCut - 1);
  record_cost(out, before, mesh);
}

std::string run(bool redundant) {
  const Flows flows{{{1, 25}, {100, 75},
                     redundant ? Flow{kBridgeLeft, kBridgeRight} : Flow{1, 100},
                     redundant ? Flow{kBridgeRight, kBridgeLeft} : Flow{100, 1}}};
  const Tick cut = redundant ? kFullCut : kCut;
  const Tick offset = cut - kCut;
  const Tick heal = kHeal + offset;
  const Tick recovery_deadline = heal + kRecoveryWindow;
  Mesh::Config config;
  config.max_nodes = kNodeCount;
  config.max_neighbors = 3;
  config.energy.idle_uw = 0;
  config.energy.sleep_uw = 1000000;
  config.routing.route_lease_ns = kRouteLease;
  Mesh mesh(config);
  std::set<const void*> cores;
  for (Tick id = 1; id <= kNodeCount; ++id) {
    check(mesh.add_node(id, {{0, 25000}}), "could not create a device");
    const auto* core = mesh.core_handle(id);
    require(core && cores.insert(core).second, "device core is missing or shared");
  }
  for (Tick id = 1; id < kNodeCount; ++id)
    check(mesh.set_link(id, id + 1, true, 0), "could not connect adjacent devices");
  check(mesh.set_link(1, kBridgeLeft, true, 0), "could not close left ring");
  check(mesh.set_link(kBridgeRight, kNodeCount, true, 0), "could not close right ring");

  if (redundant)
    check(mesh.set_link(kBackupLeft, kBackupRight, true, 0), "could not add backup bridge");

  std::ostringstream out;
  out << "{\"nodes\":" << cores.size() << ",\"cut_ns\":" << cut
      << ",\"heal_ns\":" << heal << ",\"connected\":{\"attempted\":4,";
  auto before = counters(mesh);
  auto inbox = inbox_sizes(mesh, flows);
  for (const auto flow : flows) send(mesh, flow, 10);
  advance(mesh, kCut - 1);
  record_deliveries(out, mesh, flows, inbox, {1, 1, 1, 1}, 10, kCut - 1);
  record_cost(out, before, mesh);

  if (redundant) fail_over(out, mesh, flows);

  out << "},\"partitioned\":{\"attempted\":6,";
  before = counters(mesh);
  inbox = inbox_sizes(mesh, flows);
  const auto left = redundant ? kBackupLeft : kBridgeLeft;
  const auto right = redundant ? kBackupRight : kBridgeRight;
  check(mesh.set_link(left, right, false, cut), "could not cut last bridge");
  send(mesh, flows[2], cut + 1);
  send(mesh, flows[3], cut + 1);
  advance(mesh, kSleepStart + offset - 1);
  require(mesh.stats().drop_link > before.stats.drop_link, "bridge cut caused no link drop");
  check(mesh.set_sleeping(kSleeper, true, kSleepStart + offset), "could not schedule sleep");
  for (const auto flow : flows) send(mesh, flow, kPartitionProbe + offset);
  advance(mesh, kWake + offset - 1);
  require(mesh.is_sleeping(kSleeper), "redundant node did not sleep");
  record_deliveries(out, mesh, flows, inbox, {1, 1, 0, 0}, kPartitionProbe + offset, kWake + offset - 1);
  check(mesh.set_sleeping(kSleeper, false, kWake + offset), "could not schedule wake");
  advance(mesh, heal - 1);
  require(!mesh.is_sleeping(kSleeper), "redundant node did not wake");
  require(inbox_sizes(mesh, flows) == InboxSizes{
              inbox[0] + 1, inbox[1] + 1, inbox[2], inbox[3]},
          "unexpected late delivery while partitioned");
  require(mesh.stats().route_buffer_expired - before.stats.route_buffer_expired == 2,
          "partitioned samples did not expire");
  require(mesh.energy(kSleeper).sleep_uj > 0, "sleep energy was not accounted");
  record_cost(out, before, mesh);

  out << "},\"recovered\":{\"attempted\":2,";
  before = counters(mesh);
  inbox = inbox_sizes(mesh, flows);
  require(mesh.routes(flows[2].source, flows[2].destination, mesh.now()).empty() &&
              mesh.routes(flows[3].source, flows[3].destination, mesh.now()).empty(),
          "cross-partition route survived the outage");
  check(mesh.set_link(left, right, true, heal), "could not restore bridge");
  send(mesh, flows[2], heal);
  send(mesh, flows[3], heal);
  // Delivery.time_ns is the sampling timestamp. Observe inbox arrival separately.
  std::array<Tick, 2> arrivals{};
  for (Tick now = heal; now <= recovery_deadline && (!arrivals[0] || !arrivals[1]); ++now) {
    advance(mesh, now);
    for (std::size_t i = 0; i < arrivals.size(); ++i)
      if (!arrivals[i] && mesh.deliveries(flows[i + 2].destination).size() > inbox[i + 2])
        arrivals[i] = now;
  }
  require(arrivals[0] && arrivals[1], "cross-partition delivery did not recover");
  advance(mesh, recovery_deadline);
  require(mesh.stats().route_updates > before.stats.route_updates &&
              mesh.stats().control_tx > before.stats.control_tx,
          "recovery did not run autonomous route discovery");
  if (redundant)
    require(uses_backup(mesh, flows[2]) && uses_backup(mesh, flows[3]),
            "recovered routes did not use the restored backup bridge");
  record_deliveries(out, mesh, flows, inbox, {0, 0, 1, 1}, heal, recovery_deadline);
  out << ",\"left_to_right_recovery_ns\":" << arrivals[0] - heal
      << ",\"right_to_left_recovery_ns\":" << arrivals[1] - heal;
  record_cost(out, before, mesh);
  out << "}}";
  return out.str();
}
}  // namespace

int main(int argc, char* argv[]) {
  try {
    const bool redundant = argc == 2 && std::string_view(argv[1]) == "--redundant";
    require(argc == 1 || redundant, "usage: uim-s4-partition-recovery [--redundant]");
    const auto first = run(redundant);
    require(first == run(redundant), "experiment did not replay deterministically");
    std::cout << first << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
