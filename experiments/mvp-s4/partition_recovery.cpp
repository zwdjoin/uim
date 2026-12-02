#include "../mvp-s3/mesh.hpp"

#include <array>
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
constexpr Tick kRecoveryDeadline = kHeal + 300;

struct Flow {
  Tick source;
  Tick destination;
};
constexpr std::array<Flow, 4> kFlows{{{1, 25}, {100, 75}, {1, 100}, {100, 1}}};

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

std::array<std::size_t, kFlows.size()> inbox_sizes(const Mesh& mesh) {
  std::array<std::size_t, kFlows.size()> sizes{};
  for (std::size_t i = 0; i < kFlows.size(); ++i)
    sizes[i] = mesh.deliveries(kFlows[i].destination).size();
  return sizes;
}

void record_deliveries(std::ostream& out, const Mesh& mesh,
                       const std::array<std::size_t, kFlows.size()>& before,
                       const std::array<std::size_t, kFlows.size()>& expected,
                       Tick first_sample, Tick last_sample) {
  out << "\"deliveries\":[";
  bool first = true;
  for (std::size_t i = 0; i < kFlows.size(); ++i) {
    const auto flow = kFlows[i];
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

std::string run() {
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

  std::ostringstream out;
  out << "{\"nodes\":" << cores.size() << ",\"cut_ns\":" << kCut
      << ",\"heal_ns\":" << kHeal << ",\"connected\":{\"attempted\":4,";
  auto before = counters(mesh);
  auto inbox = inbox_sizes(mesh);
  for (const auto flow : kFlows) send(mesh, flow, 10);
  advance(mesh, kCut - 1);
  record_deliveries(out, mesh, inbox, {1, 1, 1, 1}, 10, kCut - 1);
  record_cost(out, before, mesh);

  out << "},\"partitioned\":{\"attempted\":6,";
  before = counters(mesh);
  inbox = inbox_sizes(mesh);
  check(mesh.set_link(kBridgeLeft, kBridgeRight, false, kCut), "could not cut bridge");
  send(mesh, kFlows[2], kCut + 1);
  send(mesh, kFlows[3], kCut + 1);
  advance(mesh, kSleepStart - 1);
  require(mesh.stats().drop_link > before.stats.drop_link, "bridge cut caused no link drop");
  check(mesh.set_sleeping(kSleeper, true, kSleepStart), "could not schedule sleep");
  for (const auto flow : kFlows) send(mesh, flow, kPartitionProbe);
  advance(mesh, kWake - 1);
  require(mesh.is_sleeping(kSleeper), "redundant node did not sleep");
  record_deliveries(out, mesh, inbox, {1, 1, 0, 0}, kPartitionProbe, kWake - 1);
  check(mesh.set_sleeping(kSleeper, false, kWake), "could not schedule wake");
  advance(mesh, kHeal - 1);
  require(!mesh.is_sleeping(kSleeper), "redundant node did not wake");
  require(inbox_sizes(mesh) == std::array<std::size_t, 4>{
              inbox[0] + 1, inbox[1] + 1, inbox[2], inbox[3]},
          "unexpected late delivery while partitioned");
  require(mesh.stats().route_buffer_expired - before.stats.route_buffer_expired == 2,
          "partitioned samples did not expire");
  require(mesh.energy(kSleeper).sleep_uj > 0, "sleep energy was not accounted");
  record_cost(out, before, mesh);

  out << "},\"recovered\":{\"attempted\":2,";
  before = counters(mesh);
  inbox = inbox_sizes(mesh);
  require(mesh.routes(kFlows[2].source, kFlows[2].destination, mesh.now()).empty() &&
              mesh.routes(kFlows[3].source, kFlows[3].destination, mesh.now()).empty(),
          "cross-partition route survived the outage");
  check(mesh.set_link(kBridgeLeft, kBridgeRight, true, kHeal), "could not restore bridge");
  send(mesh, kFlows[2], kHeal);
  send(mesh, kFlows[3], kHeal);
  // Delivery.time_ns is the sampling timestamp. Observe inbox arrival separately.
  std::array<Tick, 2> arrivals{};
  for (Tick now = kHeal; now <= kRecoveryDeadline && (!arrivals[0] || !arrivals[1]); ++now) {
    advance(mesh, now);
    for (std::size_t i = 0; i < arrivals.size(); ++i)
      if (!arrivals[i] && mesh.deliveries(kFlows[i + 2].destination).size() > inbox[i + 2])
        arrivals[i] = now;
  }
  require(arrivals[0] && arrivals[1], "cross-partition delivery did not recover");
  advance(mesh, kRecoveryDeadline);
  require(mesh.stats().route_updates > before.stats.route_updates &&
              mesh.stats().control_tx > before.stats.control_tx,
          "recovery did not run autonomous route discovery");
  record_deliveries(out, mesh, inbox, {0, 0, 1, 1}, kHeal, kRecoveryDeadline);
  out << ",\"left_to_right_recovery_ns\":" << arrivals[0] - kHeal
      << ",\"right_to_left_recovery_ns\":" << arrivals[1] - kHeal;
  record_cost(out, before, mesh);
  out << "}}";
  return out.str();
}
}  // namespace

int main() {
  try {
    const auto first = run();
    require(first == run(), "experiment did not replay deterministically");
    std::cout << first << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
