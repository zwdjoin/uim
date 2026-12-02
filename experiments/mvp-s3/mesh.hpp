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
struct Stats {std::uint64_t tx=0,rx=0,forwarded=0,drop_link=0,drop_capacity=0,duplicate=0,drop_offline=0,drop_ttl=0,drop_energy=0,drop_sleep=0,sleep_requests=0,sleep_approvals=0,sleep_vetoes=0,sleep_commits=0,sleep_wakeups=0,control_tx=0,control_rx=0,route_updates=0,drop_route=0,route_switches=0,route_buffered=0,route_buffer_expired=0,route_buffer_overflow=0,delivered_hop_count=0;};
struct EnergyTotals {std::uint64_t initial_uj=0,remaining_uj=0,tx_uj=0,rx_uj=0,sample_uj=0,idle_uj=0,sleep_uj=0,denied=0;std::uint64_t consumed_uj()const{return initial_uj-remaining_uj;}};
struct RouteAdvertisement {std::uint64_t neighbor_id=0,remaining_energy_uj=0,expected_forward_energy_uj=0,expires_at_ns=0;std::uint16_t link_quality_per_mille=1000;std::vector<std::uint64_t> path;};
struct LearnedRoute {std::uint64_t destination=0,next_hop=0,sequence=0,expires_at_ns=0,remaining_energy_uj=0,expected_forward_energy_uj=0;std::uint16_t link_quality_per_mille=1000;std::uint32_t hops=0;std::vector<std::uint64_t> path;};
enum class RoutePolicy { SHORTEST, ENERGY_AWARE, LINK_QUALITY, ENERGY_AND_QUALITY };
struct RoutePolicyConfig {RoutePolicy policy=RoutePolicy::SHORTEST;std::uint64_t hop_cost=1000000,forward_energy_weight=1000,low_energy_threshold_uj=100000,low_energy_penalty=500000,link_quality_weight=1000,switch_hysteresis=1000,route_lease_ns=1000,discovery_backoff_ns=50;};
class Mesh {
public:
 struct Config { std::size_t max_nodes=10; std::size_t max_neighbors=10; uim_energy::Config energy{}; RoutePolicyConfig routing{}; std::uint64_t sleep_prepare_timeout_ns=20; std::size_t max_pending_route_samples_per_node=16; };
 Mesh();explicit Mesh(Config config);~Mesh();Mesh(const Mesh&)=delete;Mesh& operator=(const Mesh&)=delete;
 Status add_node(std::uint64_t,std::vector<uim_s1::Point>);
 Status add_node(std::uint64_t,std::vector<uim_s1::Point>,uim_energy::Config);
 Status set_link(std::uint64_t a,std::uint64_t b,bool up,std::uint64_t at,std::uint16_t quality_per_mille=1000);
 Status set_online(std::uint64_t id,bool online,std::uint64_t at);
 Status set_sleeping(std::uint64_t id,bool sleeping,std::uint64_t at);
 Status request_coordinated_sleep(std::uint64_t id,std::uint64_t at,
                                 std::uint64_t duration_ns);
 bool is_sleeping(std::uint64_t id) const;
 Status hello(std::uint64_t source,std::uint64_t at);
 Status send_sample(std::uint64_t source,std::uint64_t destination,std::uint32_t hop_limit,std::uint64_t at);
 Status send_routed_sample(std::uint64_t source,std::uint64_t destination,
                           const std::vector<std::uint64_t>& path,
                           std::uint64_t at);
 Status advertise_route(std::uint64_t source,std::uint64_t destination,
                        const std::vector<std::uint64_t>& path,
                        std::uint64_t expected_forward_energy_uj,
                        std::uint16_t link_quality_per_mille,
                        std::uint64_t expires_at_ns,std::uint64_t at);
 Status discover_route(std::uint64_t source,std::uint64_t destination,
                       std::uint32_t hop_limit,std::uint64_t at);
 std::vector<LearnedRoute> routes(std::uint64_t node,std::uint64_t destination,
                                  std::uint64_t now_ns) const;
 std::uint64_t selected_next_hop(std::uint64_t node,std::uint64_t destination) const;
 Status send_autonomous_sample(std::uint64_t source,std::uint64_t destination,
                               std::uint32_t hop_limit,std::uint64_t at);
 Status run_until(std::uint64_t);
 std::vector<std::uint64_t> neighbors(std::uint64_t) const;
 std::vector<RouteAdvertisement> route_advertisements(std::uint64_t receiver,
                        std::uint64_t destination,std::uint64_t now_ns) const;
 const std::vector<Delivery>& deliveries(std::uint64_t) const;
 const void* core_handle(std::uint64_t) const;
 Status test_set_sequence(std::uint64_t id,std::uint64_t next);
 Status test_set_ttl_drops(std::uint64_t value);
 Status test_replay_last(std::uint64_t at);
 Stats stats() const;EnergyTotals energy(std::uint64_t) const;EnergyTotals energy_totals() const;std::uint64_t now() const;
private:struct Impl;std::unique_ptr<Impl> p;
};
}
