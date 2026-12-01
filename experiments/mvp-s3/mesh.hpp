#pragma once
#include "runtime.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
namespace uim_s3 {
enum class Status { OK, INVALID, CAPACITY, OVERFLOW_ERROR };
struct Delivery { std::uint64_t origin,destination,sequence,time_ns;std::int32_t temperature_mdegc; };
struct Stats {std::uint64_t tx=0,rx=0,forwarded=0,drop_link=0,drop_capacity=0,duplicate=0,drop_offline=0,drop_ttl=0;};
class Mesh {
public:
 struct Config { std::size_t max_nodes=10; std::size_t max_neighbors=10; };
 Mesh();explicit Mesh(Config config);~Mesh();Mesh(const Mesh&)=delete;Mesh& operator=(const Mesh&)=delete;
 Status add_node(std::uint64_t,std::vector<uim_s1::Point>);
 Status set_link(std::uint64_t a,std::uint64_t b,bool up,std::uint64_t at);
 Status set_online(std::uint64_t id,bool online,std::uint64_t at);
 Status hello(std::uint64_t source,std::uint64_t at);
 Status send_sample(std::uint64_t source,std::uint64_t destination,std::uint32_t hop_limit,std::uint64_t at);
 Status run_until(std::uint64_t);
 std::vector<std::uint64_t> neighbors(std::uint64_t) const;
 const std::vector<Delivery>& deliveries(std::uint64_t) const;
 const void* core_handle(std::uint64_t) const;
 Status test_set_sequence(std::uint64_t id,std::uint64_t next);
 Status test_set_ttl_drops(std::uint64_t value);
 Status test_replay_last(std::uint64_t at);
 Stats stats() const;std::uint64_t now() const;
private:struct Impl;std::unique_ptr<Impl> p;
};
}
