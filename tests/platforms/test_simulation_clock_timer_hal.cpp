#include "des_loop.hpp"
#include "clock_timer_hal.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace uim::platforms::simulation {
class SimulationClockTimerHalTestAccess {
 public:
  static void set_generation(SimulationClockTimerHal& hal, std::size_t index,
                             std::uint32_t generation) {
    hal.slots_[index].generation = generation;
  }
  static uim::sim::EventToken scheduler_token(const SimulationClockTimerHal& hal,
                                               std::size_t index) {
    return hal.slots_[index].scheduler_token;
  }
};
}  // namespace uim::platforms::simulation

namespace uim::sim {
class EventSchedulerTestAccess {
 public:
  static void exhaust_sequence(EventScheduler& scheduler) {
    scheduler.sequence_exhausted_ = true;
  }
  static void exhaust_delta(EventScheduler& scheduler) {
    scheduler.has_processed_timestamp_ = true;
    scheduler.processed_time_ns_ = scheduler.clock_.now_ns();
    scheduler.last_processed_delta_ = std::numeric_limits<std::uint64_t>::max();
  }
};
}  // namespace uim::sim

namespace {
using uim::platforms::simulation::ClockTimerStatus;
using uim::platforms::simulation::SimulationClockTimerHal;
using uim::platforms::simulation::WakeToken;
using uim::sim::DesLoop;
using uim::sim::SchedulerStatus;

void test_clock_capacity_and_isolation() {
  DesLoop loop(10, 4);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 2);
  assert(hal.now_ns() == 10);
  WakeToken a{};
  WakeToken b{};
  assert(hal.arm_wake(20, 100, &a) == ClockTimerStatus::Ok);
  assert(hal.arm_wake(20, 200, &b) == ClockTimerStatus::Ok);
  assert(a.slot_index != b.slot_index);
  assert(hal.arm_wake(20, 300, &b) == ClockTimerStatus::Full);
  assert(loop.scheduler().size() == 2);
  assert(hal.disarm_wake(100) == ClockTimerStatus::Ok);
  assert(hal.disarm_wake(100) == ClockTimerStatus::Ok);
  WakeToken c{};
  assert(hal.arm_wake(20, 300, &c) == ClockTimerStatus::Ok);
  assert(c.slot_index == a.slot_index && c.generation > a.generation);
  assert(loop.scheduler().size() == 2);
}

void test_atomic_update_failures_and_recovery() {
  DesLoop loop(10, 1);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 2);
  WakeToken original{};
  assert(hal.arm_wake(20, 7, &original) == ClockTimerStatus::Ok);
  WakeToken unchanged{55, 66};
  assert(hal.arm_wake(0, 7, &unchanged) == ClockTimerStatus::PastDeadline);
  assert(unchanged.slot_index == 55 && unchanged.generation == 66);
  assert(loop.scheduler().size() == 1);
  std::uint64_t deadline = 0;
  assert(loop.scheduler().next_deadline(&deadline) == SchedulerStatus::Ok);
  assert(deadline == 20);
  WakeToken updated{};
  assert(hal.arm_wake(30, 7, &updated) == ClockTimerStatus::Ok);
  assert(updated.slot_index == original.slot_index &&
         updated.generation > original.generation);
  assert(loop.scheduler().size() == 1);
  assert(loop.scheduler().next_deadline(&deadline) == SchedulerStatus::Ok);
  assert(deadline == 30);
}

void test_consume_rearm_and_stale_generation() {
  DesLoop loop(0, 4);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1);
  WakeToken first{};
  assert(hal.arm_wake(0, 42, &first) == ClockTimerStatus::Ok);
  uim::sim::IndexedEvent event{};
  assert(loop.scheduler().pop_next_due(&event) == SchedulerStatus::Ok);
  std::uint64_t owner = 0;
  assert(hal.consume_wake_event(event.event_key, &owner) == ClockTimerStatus::Ok);
  assert(owner == 42);
  assert(hal.consume_wake_event(event.event_key, &owner) == ClockTimerStatus::StaleEvent);
  WakeToken next{};
  assert(hal.arm_wake(5, 42, &next) == ClockTimerStatus::Ok);
  assert(next.slot_index == first.slot_index && next.generation > first.generation);
  assert(hal.consume_wake_event(event.event_key, &owner) == ClockTimerStatus::StaleEvent);
  assert(loop.scheduler().size() == 1);
  assert(hal.disarm_wake(42) == ClockTimerStatus::Ok);
  assert(loop.scheduler().size() == 0);
}

void test_owner_uniqueness_and_output_validation() {
  DesLoop loop(3, 4);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 2);
  WakeToken token{};
  assert(hal.arm_wake(3, 11, nullptr) == ClockTimerStatus::InvalidArgument);
  assert(hal.arm_wake(3, 11, &token) == ClockTimerStatus::Ok);
  WakeToken updated{};
  assert(hal.arm_wake(3, 11, &updated) == ClockTimerStatus::Ok);
  assert(loop.scheduler().size() == 1);
  assert(hal.consume_wake_event(
             (static_cast<std::uint64_t>(updated.slot_index) << 32) |
                 updated.generation,
             nullptr) == ClockTimerStatus::InvalidArgument);
}


void test_scheduler_full_rollback() {
  DesLoop loop(0, 1);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1);
  uim::sim::EventToken blocker{};
  assert(loop.scheduler().schedule(5, 0, 900, &blocker) == SchedulerStatus::Ok);
  WakeToken unchanged{77, 88};
  assert(hal.arm_wake(5, 1, &unchanged) == ClockTimerStatus::Full);
  assert(unchanged.slot_index == 77 && unchanged.generation == 88);
  assert(hal.disarm_wake(1) == ClockTimerStatus::Ok);
  assert(loop.scheduler().size() == 1);
  assert(loop.scheduler().cancel(blocker) == SchedulerStatus::Ok);
  assert(hal.arm_wake(5, 1, &unchanged) == ClockTimerStatus::Ok);
}

void test_stale_scheduler_token_fault_recovery() {
  DesLoop loop(0, 2);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1);
  WakeToken token{};
  assert(hal.arm_wake(5, 2, &token) == ClockTimerStatus::Ok);
  const auto scheduler_token =
      uim::platforms::simulation::SimulationClockTimerHalTestAccess::scheduler_token(hal, token.slot_index);
  assert(loop.scheduler().cancel(scheduler_token) == SchedulerStatus::Ok);
  WakeToken updated{};
  assert(hal.arm_wake(6, 2, &updated) == ClockTimerStatus::Internal);
  assert(hal.arm_wake(6, 2, &updated) == ClockTimerStatus::Internal);
  assert(hal.disarm_wake(2) == ClockTimerStatus::Ok);
  assert(hal.arm_wake(6, 2, &updated) == ClockTimerStatus::Ok);
}

void test_stale_scheduler_token_disarm_fault_recovery() {
  DesLoop loop(0, 2);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1);
  WakeToken token{};
  assert(hal.arm_wake(0, 22, &token) == ClockTimerStatus::Ok);
  uim::sim::IndexedEvent event{};
  assert(loop.scheduler().pop_next_due(&event) == SchedulerStatus::Ok);
  assert(hal.disarm_wake(22) == ClockTimerStatus::Internal);
  WakeToken unchanged{8, 9};
  assert(hal.arm_wake(6, 22, &unchanged) == ClockTimerStatus::Internal);
  assert(unchanged.slot_index == 8 && unchanged.generation == 9);
  assert(hal.disarm_wake(22) == ClockTimerStatus::Ok);
  assert(hal.arm_wake(6, 22, &unchanged) == ClockTimerStatus::Ok);
}

void test_generation_exhaustion_and_slot_selection() {
  DesLoop loop(0, 2);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 2);
  uim::platforms::simulation::SimulationClockTimerHalTestAccess::set_generation(
      hal, 0, std::numeric_limits<std::uint32_t>::max());
  WakeToken token{};
  assert(hal.arm_wake(1, 3, &token) == ClockTimerStatus::Ok);
  assert(token.slot_index == 1);
  DesLoop exhausted_loop(0, 1);
  SimulationClockTimerHal exhausted(exhausted_loop.clock(), exhausted_loop.scheduler(), 1);
  uim::platforms::simulation::SimulationClockTimerHalTestAccess::set_generation(
      exhausted, 0, std::numeric_limits<std::uint32_t>::max());
  WakeToken unchanged{4, 5};
  assert(exhausted.arm_wake(1, 4, &unchanged) == ClockTimerStatus::GenerationExhausted);
  assert(unchanged.slot_index == 4 && unchanged.generation == 5);
}

void test_sequence_and_delta_exhaustion_preserve_armed_wake() {
  DesLoop sequence_loop(0, 2);
  SimulationClockTimerHal sequence_hal(sequence_loop.clock(), sequence_loop.scheduler(), 1);
  WakeToken initial{};
  assert(sequence_hal.arm_wake(1, 5, &initial) == ClockTimerStatus::Ok);
  uim::sim::EventSchedulerTestAccess::exhaust_sequence(sequence_loop.scheduler());
  WakeToken unchanged{};
  assert(sequence_hal.arm_wake(2, 5, &unchanged) == ClockTimerStatus::SequenceExhausted);
  std::uint64_t deadline = 0;
  assert(sequence_loop.scheduler().next_deadline(&deadline) == SchedulerStatus::Ok);
  assert(deadline == 1);

  DesLoop delta_loop(0, 2);
  SimulationClockTimerHal delta_hal(delta_loop.clock(), delta_loop.scheduler(), 1);
  assert(delta_hal.arm_wake(1, 6, &initial) == ClockTimerStatus::Ok);
  uim::sim::EventSchedulerTestAccess::exhaust_delta(delta_loop.scheduler());
  assert(delta_hal.arm_wake(0, 6, &unchanged) == ClockTimerStatus::DeltaExhausted);
  assert(delta_loop.scheduler().next_deadline(&deadline) == SchedulerStatus::Ok);
  assert(deadline == 1);
}

struct ConsumeContext {
  SimulationClockTimerHal* hal;
  std::uint64_t owners[2]{};
  std::size_t count = 0;
};

uim::sim::DispatchStatus consume_dispatch(std::uint64_t event_key,
                                          void* context) noexcept {
  auto* consume = static_cast<ConsumeContext*>(context);
  if (consume->count >= 2) {
    return uim::sim::DispatchStatus::Failed;
  }
  if (consume->hal->consume_wake_event(event_key,
                                        &consume->owners[consume->count]) !=
      ClockTimerStatus::Ok) {
    return uim::sim::DispatchStatus::Failed;
  }
  ++consume->count;
  return uim::sim::DispatchStatus::Ok;
}

void test_same_time_wakes_are_independent() {
  DesLoop loop(0, 4);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 2);
  WakeToken first{};
  WakeToken second{};
  assert(hal.arm_wake(5, 10, &first) == ClockTimerStatus::Ok);
  assert(hal.arm_wake(5, 20, &second) == ClockTimerStatus::Ok);
  ConsumeContext context{&hal};
  const uim::sim::RunResult result =
      loop.run_until(5, 2, consume_dispatch, &context);
  assert(result.status == uim::sim::DesStatus::Ok);
  assert(result.events_dispatched == 2 && context.count == 2);
  assert(context.owners[0] == 10 && context.owners[1] == 20);
  assert(loop.scheduler().size() == 0);
}

void test_capacity_width_rejected() {
  DesLoop loop(0, 1);
  bool threw = false;
  try {
    SimulationClockTimerHal hal(
        loop.clock(), loop.scheduler(),
        static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()) + 1U);
  } catch (const std::length_error&) {
    threw = true;
  }
  assert(threw);
}
}  // namespace

int main() {
  test_clock_capacity_and_isolation();
  test_atomic_update_failures_and_recovery();
  test_consume_rearm_and_stale_generation();
  test_owner_uniqueness_and_output_validation();
  test_scheduler_full_rollback();
  test_stale_scheduler_token_fault_recovery();
  test_stale_scheduler_token_disarm_fault_recovery();
  test_generation_exhaustion_and_slot_selection();
  test_sequence_and_delta_exhaustion_preserve_armed_wake();
  test_same_time_wakes_are_independent();
  test_capacity_width_rejected();
  std::cout << "simulation clock timer HAL tests passed\n";
  return 0;
}
