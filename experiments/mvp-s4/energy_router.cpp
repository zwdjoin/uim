#include "energy_router.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>
#include <tuple>

namespace uim_s4 {
namespace {
constexpr std::uint64_t kMaxWeight = 1000000000000ULL;
constexpr std::uint64_t kMaxEnergyWeight = 1000;
constexpr std::uint64_t kEnergyScale = 1000;
constexpr std::uint64_t kMaxEnergyEstimate = 1000000000000ULL;

std::uint64_t add_sat(std::uint64_t a, std::uint64_t b) {
  return a > UINT64_MAX - b ? UINT64_MAX : a + b;
}

bool valid_path(std::uint64_t local, std::uint64_t destination,
                const RouteCandidate& candidate, std::size_t max_nodes) {
  if (!candidate.neighbor_id || candidate.advertised_path.empty() ||
      candidate.advertised_path.size() >= max_nodes ||
      candidate.advertised_path.front() != candidate.neighbor_id ||
      candidate.advertised_path.back() != destination ||
      std::find(candidate.advertised_path.begin(), candidate.advertised_path.end(),
                local) != candidate.advertised_path.end())
    return false;
  std::set<std::uint64_t> unique(candidate.advertised_path.begin(),
                                 candidate.advertised_path.end());
  return unique.size() == candidate.advertised_path.size();
}

std::uint64_t score_for(const RouteCandidate& c, const EnergyRouteConfig& config) {
  const auto hops = static_cast<std::uint64_t>(c.advertised_path.size());
  std::uint64_t score = hops > UINT64_MAX / config.hop_cost
                            ? UINT64_MAX
                            : hops * config.hop_cost;
  const auto weighted_forward =
      std::min(c.expected_forward_energy_uj, kMaxEnergyEstimate) *
      config.forward_energy_cost_weight;
  score = add_sat(score, weighted_forward);
  const auto quality_penalty =
      static_cast<std::uint64_t>(1000 - c.link_quality_per_mille) * 1000;
  score = add_sat(score, quality_penalty);

  const auto expected = std::min(c.expected_forward_energy_uj,
                                 kMaxEnergyEstimate);
  const auto reserve = std::max<std::uint64_t>(1, c.remaining_energy_uj);
  const auto burden = (expected * kEnergyScale) / reserve;
  score = add_sat(score, burden);

  if (c.remaining_energy_uj < config.low_energy_threshold_uj &&
      config.low_energy_threshold_uj) {
    const auto shortage = config.low_energy_threshold_uj - c.remaining_energy_uj;
    const auto scaled = shortage * kEnergyScale / config.low_energy_threshold_uj;
    score = add_sat(score, config.low_energy_penalty * scaled / kEnergyScale);
  }
  return score;
}
}  // namespace

EnergyRouter::EnergyRouter(EnergyRouteConfig config) : config_(config) {
  if (!config_.hop_cost || config_.hop_cost > kMaxWeight ||
      config_.forward_energy_cost_weight > kMaxEnergyWeight ||
      config_.low_energy_penalty > kMaxWeight ||
      config_.low_energy_threshold_uj > kMaxEnergyEstimate ||
      config_.minimum_local_energy_uj > kMaxEnergyEstimate ||
      config_.switch_hysteresis > kMaxWeight || !config_.max_path_nodes ||
      config_.max_path_nodes > 100)
    throw std::invalid_argument("energy route configuration");
}

RouteDecision EnergyRouter::choose(
    std::uint64_t local_id, std::uint64_t destination,
    std::uint64_t local_remaining_energy_uj,
    const std::vector<RouteCandidate>& neighbors, std::uint64_t now_ns) {
  if (!local_id || !destination || local_id == destination)
    return {};
  if (local_remaining_energy_uj < config_.minimum_local_energy_uj) {
    previous_.erase(destination);
    return {};
  }

  struct Scored { const RouteCandidate* candidate; std::uint64_t score; };
  std::vector<Scored> valid;
  for (const auto& c : neighbors) {
    if (!c.online || c.sleeping || now_ns >= c.expires_at_ns ||
        c.remaining_energy_uj < c.expected_forward_energy_uj ||
        c.link_quality_per_mille == 0 || c.link_quality_per_mille > 1000 ||
        !valid_path(local_id, destination, c, config_.max_path_nodes))
      continue;
    valid.push_back({&c, score_for(c, config_)});
  }
  if (valid.empty()) {
    previous_.erase(destination);
    return {};
  }

  const auto best = *std::min_element(valid.begin(), valid.end(),
      [](const Scored& a, const Scored& b) {
        return std::tie(a.score, a.candidate->advertised_path) <
               std::tie(b.score, b.candidate->advertised_path);
      });

  auto selected = best;
  const auto old = previous_.find(destination);
  if (old != previous_.end()) {
    const auto previous = std::find_if(valid.begin(), valid.end(),
        [&](const Scored& item) {
          return item.candidate->neighbor_id == old->second.next_hop;
        });
    if (previous != valid.end() &&
        add_sat(best.score, config_.switch_hysteresis) >= previous->score)
      selected = *previous;
  }
  if (old != previous_.end() && old->second.next_hop !=
                                    selected.candidate->neighbor_id)
    ++route_changes_;

  previous_[destination] = {selected.candidate->neighbor_id, selected.score};
  RouteDecision decision;
  decision.found = true;
  decision.next_hop = selected.candidate->neighbor_id;
  decision.score = selected.score;
  decision.path.reserve(selected.candidate->advertised_path.size() + 1);
  decision.path.push_back(local_id);
  decision.path.insert(decision.path.end(),
                       selected.candidate->advertised_path.begin(),
                       selected.candidate->advertised_path.end());
  return decision;
}
}  // namespace uim_s4
