#include "virtual_clock.hpp"

#include <cstdint>
#include <iostream>
#include <limits>

namespace uim::sim {

class VirtualClockTestAccess final {
 public:
  static ClockStatus advance_to(VirtualClock& clock,
                                std::uint64_t target_ns) noexcept {
    return clock.advance_to(target_ns);
  }
};

}  // namespace uim::sim

namespace {

int failures = 0;

void expect(bool condition, const char* name) {
  if (!condition) {
    std::cerr << "FAIL: " << name << '\n';
    ++failures;
  }
}

void test_initial_and_monotonic_advance() {
  uim::sim::VirtualClock clock{17};
  expect(clock.now_ns() == 17, "initial value");
  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 42) ==
             uim::sim::ClockStatus::Ok,
         "forward advance");
  expect(clock.now_ns() == 42, "forward value");
  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 42) ==
             uim::sim::ClockStatus::Ok,
         "same value advance");
  expect(clock.now_ns() == 42, "same value preserved");
}

void test_regression_rejected_without_mutation() {
  uim::sim::VirtualClock clock{42};
  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 41) ==
             uim::sim::ClockStatus::ClockRegression,
         "regression status");
  expect(clock.now_ns() == 42, "regression preserves current value");
}

void test_integer_boundaries() {
  uim::sim::VirtualClock zero{0};
  expect(zero.now_ns() == 0, "zero initial value");
  expect(uim::sim::VirtualClockTestAccess::advance_to(
             zero, std::numeric_limits<std::uint64_t>::max()) ==
             uim::sim::ClockStatus::Ok,
         "advance to uint64 maximum");
  expect(zero.now_ns() == std::numeric_limits<std::uint64_t>::max(),
         "uint64 maximum value");
  expect(uim::sim::VirtualClockTestAccess::advance_to(zero, 0) ==
             uim::sim::ClockStatus::ClockRegression,
         "zero after maximum rejected");
  expect(zero.now_ns() == std::numeric_limits<std::uint64_t>::max(),
         "maximum preserved after regression");
}

}  // namespace

int main() {
  test_initial_and_monotonic_advance();
  test_regression_rejected_without_mutation();
  test_integer_boundaries();
  if (failures != 0) {
    std::cerr << failures << " assertion(s) failed\n";
    return 1;
  }
  std::cout << "VirtualClock tests passed\n";
  return 0;
}
