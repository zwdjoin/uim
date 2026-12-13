#include "virtual_clock.hpp"

namespace uim::sim {

ClockStatus VirtualClock::advance_to(std::uint64_t target_ns) noexcept {
  if (target_ns < now_ns_) {
    return ClockStatus::ClockRegression;
  }
  now_ns_ = target_ns;
  return ClockStatus::Ok;
}

}  // namespace uim::sim
