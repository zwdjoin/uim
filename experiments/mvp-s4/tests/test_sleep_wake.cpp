#include "../engine.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
void require(bool condition, int line) {
  if (!condition) {
    std::cerr << "sleep/wake assertion at line " << line << '\n';
    throw std::runtime_error("sleep/wake assertion");
  }
}
}
#define REQUIRE(value) require((value), __LINE__)

int main() {
  try {
    uim_s3::Mesh mesh({2, 1, {100, 10, 5, 3, 10, 10}});
    REQUIRE(mesh.add_node(1, {{0, 25000}, {1, 25100}}) == uim_s3::Status::OK);
    REQUIRE(mesh.add_node(2, {{0, 25000}, {1, 25100}}) == uim_s3::Status::OK);
    REQUIRE(mesh.set_link(1, 2, true, 0) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(1, 0) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(2, 0) == uim_s3::Status::OK);
    REQUIRE(mesh.run_until(1) == uim_s3::Status::OK);
    REQUIRE(mesh.neighbors(1) == std::vector<std::uint64_t>{2});
    REQUIRE(mesh.neighbors(2) == std::vector<std::uint64_t>{1});
    REQUIRE(mesh.set_sleeping(2, true, 2) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(1, 2) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(2, 2) == uim_s3::Status::OK);
    REQUIRE(mesh.run_until(3) == uim_s3::Status::OK);
    REQUIRE(mesh.stats().drop_sleep == 2);
    REQUIRE(mesh.stats().tx == 3 && mesh.stats().rx == 2);
    REQUIRE(mesh.energy(2).tx_uj == 10 && mesh.energy(2).rx_uj == 5);

    constexpr std::uint64_t wake_time = 1000000002ULL;
    REQUIRE(mesh.set_sleeping(2, false, wake_time) == uim_s3::Status::OK);
    REQUIRE(mesh.set_sleeping(2, true, 0) == uim_s3::Status::INVALID);
    REQUIRE(mesh.run_until(wake_time) == uim_s3::Status::OK);
    REQUIRE(mesh.neighbors(1).empty() && mesh.neighbors(2).empty());
    REQUIRE(mesh.hello(1, wake_time) == uim_s3::Status::OK);
    REQUIRE(mesh.hello(2, wake_time) == uim_s3::Status::OK);
    REQUIRE(mesh.run_until(wake_time + 1) == uim_s3::Status::OK);
    REQUIRE(mesh.neighbors(1) == std::vector<std::uint64_t>{2});
    REQUIRE(mesh.neighbors(2) == std::vector<std::uint64_t>{1});
    REQUIRE(mesh.energy(2).sleep_uj == 10);

    REQUIRE(mesh.send_sample(1, 2, 1, wake_time + 2) == uim_s3::Status::OK);
    REQUIRE(mesh.run_until(wake_time + 3) == uim_s3::Status::OK);
    REQUIRE(mesh.deliveries(2).size() == 1);
    REQUIRE(mesh.deliveries(2).front().origin == 1);
    REQUIRE(mesh.stats().drop_sleep == 2 && mesh.stats().drop_energy == 0);
    REQUIRE(mesh.energy(2).remaining_uj == 55);
    const auto total = mesh.energy_totals();
    REQUIRE(total.sleep_uj == 10);
    REQUIRE(total.consumed_uj() == total.tx_uj + total.rx_uj + total.sample_uj +
                                  total.idle_uj + total.sleep_uj);
    std::cout << "sleep_drops=" << mesh.stats().drop_sleep
              << "\nwake_discovery=passed\nmessage_after_wake=passed"
              << "\nnode2_sleep_energy_uj=" << mesh.energy(2).sleep_uj << '\n';
    return 0;
  } catch (...) {
    return 1;
  }
}
