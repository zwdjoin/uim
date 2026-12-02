#pragma once
#include "runtime.hpp"
#include "../../simulator/models/energy/ledger.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
namespace uim_s3 {
enum class Status { OK, INVALID, CAPACITY, OVERFLOW_ERROR };
struct Delivery { std::uint64_t origin,destination,sequence,time_ns;std::int32_t temperature_mdegc; };
struct Stats {std::uint64_t tx=0,rx=0,forwarded=0,drop_link=0,drop_capacity=0,duplicate=0,drop_offline=0,drop_ttl=0,drop_energy=0,drop_sleep=0;};
struct EnergyTotals {std::uint64_t initial_uj=0,remaining_uj=0,tx_uj=0,rx_uj=0,sample_uj=0,idle_uj=0,sleep_uj=0,denied=0;std::uint64_t consumed_uj()const{return initial_uj-remaining_uj;}};
class Mesh {
public:
 struct Config { std::size_t max_nodes=10; std::size_t max_neighbors=10; uim_energy::Config energy{}; };
 Mesh();explicit Mesh(Config config);~Mesh();Mesh(const Mesh&)=delete;Mesh& operator=(const Mesh&)=delete;
 Status add_node(std::uint64_t,std::vector<uim_s1::Point>);
 Status add_node(std::uint64_t,std::vector<uim_s1::Point>,uim_energy::Config);
 Status set_link(std::uint64_t a,std::uint64_t b,bool up,std::uint64_t at);
 Status set_online(std::uint64_t id,bool online,std::uint64_t at);
 Status set_sleeping(std::uint64_t id,bool sleeping,std::uint64_t at);
 Status hello(std::uint64_t source,std::uint64_t at);
 Status send_sample(std::uint64_t source,std::uint64_t destination,std::uint32_t hop_limit,std::uint64_t at);
 Status run_until(std::uint64_t);
 std::vector<std::uint64_t> neighbors(std::uint64_t) const;
 const std::vector<Delivery>& deliveries(std::uint64_t) const;
 const void* core_handle(std::uint64_t) const;
 Status test_set_sequence(std::uint64_t id,std::uint64_t next);
 Status test_set_ttl_drops(std::uint64_t value);
 Status test_replay_last(std::uint64_t at);
 Stats stats() const;EnergyTotals energy(std::uint64_t) const;EnergyTotals energy_totals() const;std::uint64_t now() const;
private:struct Impl;std::unique_ptr<Impl> p;
};
}
