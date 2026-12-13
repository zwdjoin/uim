#ifndef UIM_SIM_VIRTUAL_CLOCK_HPP
#define UIM_SIM_VIRTUAL_CLOCK_HPP

#include <cstdint>

namespace uim::sim {

enum class ClockStatus {
  Ok,
  ClockRegression,
};

class DesLoop;
class VirtualClockTestAccess;

class VirtualClock final {
 public:
  explicit constexpr VirtualClock(std::uint64_t initial_ns) noexcept
      : now_ns_(initial_ns) {}

  VirtualClock(const VirtualClock&) = delete;
  VirtualClock& operator=(const VirtualClock&) = delete;
  VirtualClock(VirtualClock&&) = delete;
  VirtualClock& operator=(VirtualClock&&) = delete;

  [[nodiscard]] constexpr std::uint64_t now_ns() const noexcept {
    return now_ns_;
  }

 private:
  [[nodiscard]] ClockStatus advance_to(std::uint64_t target_ns) noexcept;

  friend class DesLoop;
  friend class VirtualClockTestAccess;

  std::uint64_t now_ns_;
};

}  // namespace uim::sim

#endif  // UIM_SIM_VIRTUAL_CLOCK_HPP
