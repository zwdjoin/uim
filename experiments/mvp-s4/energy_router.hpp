#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace uim_s4 {
struct RouteCandidate {
  std::uint64_t neighbor_id = 0;
  // Conservative bottleneck energy from this neighbor through the advertised path.
  std::uint64_t remaining_energy_uj = 0;
  std::uint64_t expected_forward_energy_uj = 0;
  std::uint16_t link_quality_per_mille = 1000;
  std::vector<std::uint64_t> advertised_path;
  bool online = true;
  bool sleeping = false;
  std::uint64_t expires_at_ns = UINT64_MAX;
};

struct EnergyRouteConfig {
  std::uint64_t hop_cost = 1000000;
  std::uint64_t forward_energy_cost_weight = 1000;
  std::uint64_t low_energy_threshold_uj = 100000;
  std::uint64_t low_energy_penalty = 500000;
  std::uint64_t switch_hysteresis = 1000;
  std::uint64_t minimum_local_energy_uj = 1000;
  std::size_t max_path_nodes = 100;
};

struct RouteDecision {
  bool found = false;
  std::uint64_t next_hop = 0;
  std::uint64_t score = 0;
  std::vector<std::uint64_t> path;
};

// Consumes only fresh route advertisements received by this device. The
// advertised path is a bounded path vector; simulator topology is not an input.
class EnergyRouter {
 public:
  explicit EnergyRouter(EnergyRouteConfig config = {});
  RouteDecision choose(std::uint64_t local_id, std::uint64_t destination,
                       std::uint64_t local_remaining_energy_uj,
                       const std::vector<RouteCandidate>& neighbors,
                       std::uint64_t now_ns);
  std::uint64_t route_changes() const { return route_changes_; }

 private:
  struct Previous { std::uint64_t next_hop; std::uint64_t score; };
  EnergyRouteConfig config_;
  std::map<std::uint64_t, Previous> previous_;
  std::uint64_t route_changes_ = 0;
};
}  // namespace uim_s4
