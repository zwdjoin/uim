#include "ledger.hpp"

#include <limits>
#include <stdexcept>

namespace uim_energy {
namespace {
constexpr std::uint64_t kNsPerSecond = 1000000000ULL;
constexpr std::uint64_t kMaximumPowerUw = 1000000ULL;

std::uint64_t action_cost(const Config& config, Action action) {
  switch (action) {
    case Action::TX: return config.tx_uj;
    case Action::RX: return config.rx_uj;
    case Action::SAMPLE: return config.sample_uj;
  }
  return 0;
}
}  // namespace

std::uint64_t Snapshot::consumed_uj() const {
  return initial_uj - remaining_uj;
}

Ledger::Ledger(Config config) : config_(config) {
  // This bound keeps rate*time arithmetic representable without compiler-
  // specific wide integers while allowing up to 1 W in this basic model.
  if (config_.idle_uw > kMaximumPowerUw || config_.sleep_uw > kMaximumPowerUw) {
    throw std::invalid_argument("energy power exceeds 1 W experiment limit");
  }
  state_.initial_uj = config_.initial_uj;
  state_.remaining_uj = config_.initial_uj;
}

bool Ledger::advance_to(std::uint64_t time_ns, bool sleeping) {
  if (time_ns < last_time_ns_) return false;
  const auto delta = time_ns - last_time_ns_;
  last_time_ns_ = time_ns;
  auto& remainder = sleeping ? sleep_remainder_ : idle_remainder_;
  const auto rate = sleeping ? config_.sleep_uw : config_.idle_uw;

  const auto seconds = delta / kNsPerSecond;
  const auto nanos = delta % kNsPerSecond;
  if (rate != 0 && seconds > std::numeric_limits<std::uint64_t>::max() / rate) {
    // The requested interval would exhaust any representable experiment budget.
    const auto spent = state_.remaining_uj;
    state_.idle_uj += sleeping ? 0 : spent;
    state_.sleep_uj += sleeping ? spent : 0;
    state_.remaining_uj = 0;
    idle_remainder_ = sleep_remainder_ = 0;
    return true;
  }
  const auto whole = seconds * rate;
  const auto fractional_product = nanos * rate + remainder;
  const auto fractional = fractional_product / kNsPerSecond;
  remainder = fractional_product % kNsPerSecond;
  const auto cost = whole + fractional;
  const auto spent = cost < state_.remaining_uj ? cost : state_.remaining_uj;
  if (sleeping) state_.sleep_uj += spent;
  else state_.idle_uj += spent;
  state_.remaining_uj -= spent;
  if (state_.remaining_uj == 0) idle_remainder_ = sleep_remainder_ = 0;
  return true;
}

bool Ledger::consume(Action action) {
  if (state_.denied == std::numeric_limits<std::uint64_t>::max()) return false;
  const auto cost = action_cost(config_, action);
  if (state_.remaining_uj < cost) {
    ++state_.denied;
    return false;
  }
  state_.remaining_uj -= cost;
  switch (action) {
    case Action::TX: state_.tx_uj += cost; break;
    case Action::RX: state_.rx_uj += cost; break;
    case Action::SAMPLE: state_.sample_uj += cost; break;
  }
  return true;
}

}  // namespace uim_energy
