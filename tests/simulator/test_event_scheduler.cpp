#include "event_scheduler.hpp"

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

class EventSchedulerTestAccess final {
 public:
  static void set_sequence(EventScheduler& scheduler,
                           std::uint64_t next_sequence) noexcept {
    scheduler.next_sequence_ = next_sequence;
    scheduler.sequence_exhausted_ = false;
  }

  static void set_processed_delta(EventScheduler& scheduler,
                                  std::uint64_t time_ns,
                                  std::uint64_t delta) noexcept {
    scheduler.has_processed_timestamp_ = true;
    scheduler.processed_time_ns_ = time_ns;
    scheduler.last_processed_delta_ = delta;
  }
};

}  // namespace uim::sim

namespace {

using uim::sim::EventScheduler;
using uim::sim::EventToken;
using uim::sim::IndexedEvent;
using uim::sim::SchedulerStatus;
using uim::sim::VirtualClock;

int failures = 0;

void expect(bool condition, const char* name) {
  if (!condition) {
    std::cerr << "FAIL: " << name << '\n';
    ++failures;
  }
}

void test_initial_delta_priority_and_fifo() {
  VirtualClock clock{10};
  EventScheduler scheduler{clock, 4};
  EventToken token{};
  expect(scheduler.schedule(10, 2, 1, &token) == SchedulerStatus::Ok,
         "initial now schedule");
  expect(scheduler.schedule(10, 0, 2, &token) == SchedulerStatus::Ok,
         "same-time priority schedule");
  expect(scheduler.schedule(11, -10, 3, &token) == SchedulerStatus::Ok,
         "future schedule");
  expect(scheduler.schedule(10, 0, 4, &token) == SchedulerStatus::Ok,
         "same-priority FIFO schedule");
  std::uint64_t deadline = 999;
  expect(scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline == 10,
         "initial deadline");

  IndexedEvent event{};
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 2 && event.order_key.delta_cycle == 0,
         "priority ascending at delta zero");
  expect(scheduler.schedule(10, -100, 5, &token) == SchedulerStatus::Ok,
         "same-time callback/idle causal schedule");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 4 && event.order_key.delta_cycle == 0,
         "priority ordering remains within current delta");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 1 && event.order_key.delta_cycle == 0,
         "unprocessed current delta precedes causal event");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 5 && event.order_key.delta_cycle == 1,
         "same-time schedule enters next delta despite priority");
  expect(clock.now_ns() == 10, "scheduler does not advance clock");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::NotDue,
         "future event is not due");
  expect(scheduler.size() == 1, "not-due event remains queued");
}

void test_time_boundaries_and_output_stability() {
  VirtualClock clock{5};
  EventScheduler scheduler{clock, 1};
  EventToken output{71, 72};
  expect(scheduler.schedule(4, 0, 1, &output) ==
             SchedulerStatus::PastDeadline,
         "past deadline rejected");
  expect(output.slot_index == 71 && output.generation == 72,
         "past deadline preserves token output");
  std::uint64_t deadline = 77;
  expect(scheduler.next_deadline(&deadline) == SchedulerStatus::Empty,
         "empty deadline status");
  expect(deadline == 77, "empty deadline preserves output");

  expect(scheduler.schedule(6, 0, 2, &output) == SchedulerStatus::Ok,
         "future deadline accepted");
  expect(scheduler.schedule(7, 0, 3, &output) == SchedulerStatus::Full,
         "capacity full");
  EventToken full_output{81, 82};
  expect(scheduler.schedule(8, 0, 4, &full_output) == SchedulerStatus::Full,
         "full reports failure");
  expect(full_output.slot_index == 81 && full_output.generation == 82,
         "full preserves token output");
  expect(scheduler.reschedule(output, 4, 0, 9) ==
             SchedulerStatus::PastDeadline,
         "past reschedule rejected");
  expect(scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline == 6,
         "past reschedule preserves old event");

  IndexedEvent untouched{uim::sim::EventOrderKey{1, 2, 3, 4}, 5};
  expect(scheduler.pop_next_due(&untouched) == SchedulerStatus::NotDue,
         "future event remains not due");
  expect(untouched.event_key == 5 && untouched.order_key.time_ns == 1,
         "not-due pop preserves output");
  expect(scheduler.pop_next_due(nullptr) == SchedulerStatus::InvalidArgument,
         "null pop output rejected");
  expect(scheduler.next_deadline(nullptr) == SchedulerStatus::InvalidArgument,
         "null deadline output rejected");

  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 6) ==
             uim::sim::ClockStatus::Ok,
         "test advances injected clock");
  expect(scheduler.pop_next_due(&untouched) == SchedulerStatus::Ok &&
             untouched.event_key == 2,
         "event pops when deadline equals now");

  const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
  VirtualClock max_clock{maximum};
  EventScheduler max_scheduler{max_clock, 2};
  EventToken max_token{};
  expect(max_scheduler.schedule(maximum, 0, 20, &max_token) ==
             SchedulerStatus::Ok,
         "uint64 maximum timestamp accepted");
  expect(max_scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline == maximum,
         "uint64 maximum deadline preserved");
  expect(max_scheduler.pop_next_due(&untouched) == SchedulerStatus::Ok &&
             untouched.event_key == 20 &&
             untouched.order_key.delta_cycle == 0,
         "uint64 maximum timestamp is due without arithmetic");
  expect(max_scheduler.schedule(maximum, 0, 21, &max_token) ==
             SchedulerStatus::Ok,
         "same maximum timestamp after processing accepted");
  expect(max_scheduler.pop_next_due(&untouched) == SchedulerStatus::Ok &&
             untouched.event_key == 21 &&
             untouched.order_key.delta_cycle == 1,
         "maximum timestamp delta advances without wrap");

  VirtualClock stale_clock{1};
  EventScheduler stale_scheduler{stale_clock, 1};
  EventToken stale_token{};
  expect(stale_scheduler.schedule(4, 0, 30, &stale_token) ==
             SchedulerStatus::Ok,
         "schedule event for stale-deadline recovery check");
  expect(uim::sim::VirtualClockTestAccess::advance_to(stale_clock, 5) ==
             uim::sim::ClockStatus::Ok,
         "test creates stale deadline state");
  expect(stale_scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline < stale_clock.now_ns(),
         "caller can detect stale heap deadline without consuming event");
  expect(stale_scheduler.cancel(stale_token) == SchedulerStatus::Ok,
         "caller can cancel stale heap event for recovery");
  expect(stale_scheduler.next_deadline(&deadline) == SchedulerStatus::Empty,
         "stale event cancellation clears deadline");
}

void test_reschedule_and_token_lifecycle() {
  VirtualClock clock{10};
  EventScheduler scheduler{clock, 4};
  EventToken a{}, b{}, c{}, d{};
  expect(scheduler.schedule(12, 1, 100, &a) == SchedulerStatus::Ok,
         "schedule A");
  expect(scheduler.schedule(12, 1, 200, &b) == SchedulerStatus::Ok,
         "schedule B");
  expect(scheduler.schedule(14, 0, 300, &c) == SchedulerStatus::Ok,
         "schedule C");
  expect(scheduler.schedule(12, 3, 250, &d) == SchedulerStatus::Ok,
         "schedule remaining current-delta item");
  expect(scheduler.reschedule(a, 12, 1, 110) == SchedulerStatus::Ok,
         "reschedule atomically replaces payload");
  std::uint64_t deadline = 0;
  expect(scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline == 12,
         "reschedule preserves earliest deadline");
  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 12) ==
             uim::sim::ClockStatus::Ok,
         "advance to scheduled deadline");
  IndexedEvent event{};
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 200 && event.order_key.delta_cycle == 0,
         "rescheduled item receives new sequence");
  expect(scheduler.reschedule(a, 12, -10, 111) == SchedulerStatus::Ok,
         "reschedule current timestamp into next delta");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 250 && event.order_key.delta_cycle == 0,
         "existing current-delta event precedes rescheduled item");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 111 && event.order_key.delta_cycle == 1,
         "rescheduled item uses next delta and new payload");
  expect(scheduler.cancel(a) == SchedulerStatus::InvalidHandle,
         "popped token is stale");
  expect(scheduler.reschedule(a, 13, 0, 999) ==
             SchedulerStatus::InvalidHandle,
         "stale token reschedule rejected");
  expect(scheduler.cancel(b) == SchedulerStatus::InvalidHandle,
         "popped old token is stale");
  expect(scheduler.cancel(c) == SchedulerStatus::Ok, "cancel future token");
  expect(scheduler.cancel(c) == SchedulerStatus::InvalidHandle,
         "duplicate cancel rejected");
}

void test_sequence_and_delta_exhaustion_atomicity() {
  VirtualClock clock{20};
  EventScheduler sequence_scheduler{clock, 2};
  uim::sim::EventSchedulerTestAccess::set_sequence(
      sequence_scheduler, std::numeric_limits<std::uint64_t>::max());
  EventToken last_sequence{};
  expect(sequence_scheduler.schedule(25, 0, 1, &last_sequence) ==
             SchedulerStatus::Ok,
         "maximum scheduler sequence accepted once");
  EventToken untouched{91, 92};
  expect(sequence_scheduler.schedule(26, 0, 2, &untouched) ==
             SchedulerStatus::SequenceExhausted,
         "scheduler sequence does not wrap");
  expect(untouched.slot_index == 91 && untouched.generation == 92,
         "sequence exhaustion preserves token output");
  expect(sequence_scheduler.reschedule(last_sequence, 27, 0, 3) ==
             SchedulerStatus::SequenceExhausted,
         "reschedule rejects exhausted sequence");
  std::uint64_t deadline = 0;
  expect(sequence_scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline == 25,
         "sequence exhaustion preserves old event");
  IndexedEvent event{};
  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 25) ==
             uim::sim::ClockStatus::Ok,
         "advance to retained maximum-sequence event");
  expect(sequence_scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 1 &&
             event.order_key.scheduler_sequence ==
                 std::numeric_limits<std::uint64_t>::max(),
         "sequence exhaustion leaves original event unchanged");
  expect(sequence_scheduler.reschedule(EventToken{999, 1}, 27, 0, 3) ==
             SchedulerStatus::SequenceExhausted,
         "sequence exhaustion blocks further reschedules");

  VirtualClock delta_clock{20};
  EventScheduler delta_scheduler{delta_clock, 1};
  EventToken active{};
  expect(delta_scheduler.schedule(22, 0, 7, &active) == SchedulerStatus::Ok,
         "schedule before delta exhaustion");
  uim::sim::EventSchedulerTestAccess::set_processed_delta(
      delta_scheduler, delta_clock.now_ns(),
      std::numeric_limits<std::uint64_t>::max());
  expect(delta_scheduler.schedule(20, 0, 8, &untouched) ==
             SchedulerStatus::DeltaExhausted,
         "delta does not wrap");
  expect(delta_scheduler.reschedule(active, 20, 0, 9) ==
             SchedulerStatus::DeltaExhausted,
         "reschedule delta exhaustion rejected");
  expect(delta_scheduler.next_deadline(&deadline) == SchedulerStatus::Ok &&
             deadline == 22,
         "delta exhaustion preserves old event");
  expect(uim::sim::VirtualClockTestAccess::advance_to(delta_clock, 22) ==
             uim::sim::ClockStatus::Ok,
         "advance to retained delta-failure event");
  expect(delta_scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.event_key == 7 &&
             event.order_key.delta_cycle == 0,
         "delta exhaustion leaves original event unchanged");
}

void test_failed_insertions_do_not_consume_sequence() {
  VirtualClock clock{0};
  EventScheduler scheduler{clock, 1};
  EventToken first{}, unchanged{10, 11};
  expect(scheduler.schedule(1, 0, 1, &first) == SchedulerStatus::Ok,
         "initial successful insertion");
  expect(scheduler.schedule(2, 0, 2, &unchanged) == SchedulerStatus::Full,
         "full insertion rejected");
  expect(scheduler.cancel(first) == SchedulerStatus::Ok,
         "free slot after failed insertion");
  EventToken third{};
  expect(scheduler.schedule(3, 0, 3, &third) == SchedulerStatus::Ok,
         "insertion after failure");
  IndexedEvent event{};
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::NotDue,
         "future remains not due");
  expect(uim::sim::VirtualClockTestAccess::advance_to(clock, 3) ==
             uim::sim::ClockStatus::Ok,
         "advance to insertion after failure");
  expect(scheduler.pop_next_due(&event) == SchedulerStatus::Ok &&
             event.order_key.scheduler_sequence == 2,
         "failed full insertion did not consume sequence");
}

}  // namespace

int main() {
  test_initial_delta_priority_and_fifo();
  test_time_boundaries_and_output_stability();
  test_reschedule_and_token_lifecycle();
  test_sequence_and_delta_exhaustion_atomicity();
  test_failed_insertions_do_not_consume_sequence();
  if (failures != 0) {
    std::cerr << failures << " assertion(s) failed\n";
    return 1;
  }
  std::cout << "EventScheduler tests passed\n";
  return 0;
}
