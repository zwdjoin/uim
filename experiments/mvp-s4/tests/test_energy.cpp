#include "../engine.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool value, int line) { if (!value) { std::cerr << "energy assertion at line " << line << '\n'; throw std::runtime_error("energy assertion"); } }
}
#define REQUIRE(value) require((value), __LINE__)

int main() {
  try {
    uim_energy::Ledger ledger({100, 5, 3, 2, 10, 2});
    REQUIRE(ledger.advance_to(400000000ULL));
    REQUIRE(ledger.advance_to(1000000000ULL));
    REQUIRE(ledger.snapshot().idle_uj == 10);
    REQUIRE(ledger.advance_to(2000000000ULL, true));
    REQUIRE(ledger.snapshot().sleep_uj == 2);
    REQUIRE(ledger.consume(uim_energy::Action::SAMPLE));
    REQUIRE(ledger.consume(uim_energy::Action::TX));
    REQUIRE(ledger.consume(uim_energy::Action::RX));
    REQUIRE(ledger.snapshot().remaining_uj == 78);
    REQUIRE(ledger.snapshot().consumed_uj() == 22);
    REQUIRE(!ledger.advance_to(1999999999ULL));

    uim_s3::Mesh mesh({2, 1, {20, 10, 12, 15, 0, 0}});
    REQUIRE(mesh.add_node(1, {{0, 25000}}) == uim_s3::Status::OK);
    REQUIRE(mesh.add_node(2, {{0, 25000}}, {10, 4, 12, 2, 0, 0}) == uim_s3::Status::OK);
    REQUIRE(mesh.set_link(1, 2, true, 0) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(1, 0) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(2, 0) == uim_s3::Status::OK);
    REQUIRE(mesh.run_until(1) == uim_s3::Status::OK);
    REQUIRE(mesh.energy(1).initial_uj == 20 && mesh.energy(2).initial_uj == 10);
    REQUIRE(mesh.energy(1).tx_uj == 10 && mesh.energy(2).tx_uj == 4);
    REQUIRE(mesh.stats().drop_energy == 2);
    REQUIRE(mesh.send_sample(1, 2, 1, 2) == uim_s3::Status::OK);
    REQUIRE(mesh.run_until(2) == uim_s3::Status::OK);
    REQUIRE(mesh.stats().drop_energy == 3);
    REQUIRE(mesh.deliveries(2).empty());
    const auto total = mesh.energy_totals();
    REQUIRE(total.initial_uj == 30 && total.remaining_uj == 16);
    REQUIRE(total.denied == 3 && total.consumed_uj() == 14);

    uim_s3::Mesh tight({2, 1, {14, 10, 0, 5, 0, 0}});
    REQUIRE(tight.add_node(1, {{0, 25000}}) == uim_s3::Status::OK);
    REQUIRE(tight.add_node(2, {{0, 25000}}, {100, 0, 0, 0, 0, 0}) == uim_s3::Status::OK);
    REQUIRE(tight.set_link(1, 2, true, 0) == uim_s3::Status::OK);
    REQUIRE(tight.send_sample(1, 2, 1, 0) == uim_s3::Status::OK);
    REQUIRE(tight.run_until(0) == uim_s3::Status::OK);
    REQUIRE(tight.stats().drop_energy == 1 && tight.stats().tx == 0);
    REQUIRE(tight.energy(1).sample_uj == 5 && tight.energy(1).tx_uj == 0);
    REQUIRE(tight.energy(1).remaining_uj == 9 && tight.energy(1).denied == 1);
    REQUIRE(tight.deliveries(2).empty() && tight.energy(2).rx_uj == 0);

    uim_s3::Mesh capacity({2, 1, {0, 0, 0, 0, 0, 0}});
    REQUIRE(capacity.add_node(1, {{0, 25000}}, {UINT64_MAX, 0, 0, 0, 0, 0}) == uim_s3::Status::OK);
    REQUIRE(capacity.add_node(2, {{0, 25000}}, {1, 0, 0, 0, 0, 0}) == uim_s3::Status::CAPACITY);
    bool rejected_power = false;
    try { uim_energy::Ledger invalid_power({1, 0, 0, 0, 1000001, 0}); (void)invalid_power; }
    catch (const std::invalid_argument&) { rejected_power = true; }
    REQUIRE(rejected_power);
    return 0;
  } catch (...) {
    return 1;
  }
}
