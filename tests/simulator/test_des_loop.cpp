#include "des_loop.hpp"

#include <cstddef>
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

using uim::sim::DesLoop;
using uim::sim::DesStatus;
using uim::sim::DispatchStatus;
using uim::sim::EventToken;
using uim::sim::RunResult;
using uim::sim::SchedulerStatus;

int failures = 0;

void expect(bool condition, const char* name) {
  if (!condition) {
    std::cerr << "FAIL: " << name << '\n';
    ++failures;
  }
}

struct DispatchContext {
  DesLoop* loop = nullptr;
  std::uint64_t seen[16]{};
  std::size_t count = 0;
  bool enqueue_current_from_one = false;
  bool fail_once_on_one = false;
  bool failed_once = false;
  bool try_reentrant_run = false;
  RunResult nested_result{DesStatus::Ok, 0};
  SchedulerStatus enqueue_status = SchedulerStatus::Ok;
};

struct BoundaryContext { std::uint64_t stop_at; std::size_t calls = 0; };
bool interrupt_at_boundary(std::uint64_t now_ns, std::uint64_t,
                           std::uint64_t, std::uint64_t, bool,
                           std::uint64_t*, void* raw) noexcept {
  auto* context = static_cast<BoundaryContext*>(raw);
  ++context->calls;
  return context->stop_at != 5U || now_ns < context->stop_at;
}
bool extend_to_safe_end(std::uint64_t now_ns, std::uint64_t,
                        std::uint64_t original_end_ns,
                        std::uint64_t safe_end_ns,
                        bool,
                        std::uint64_t* active_end_ns, void*) noexcept {
  if (now_ns == original_end_ns) *active_end_ns = safe_end_ns;
  return true;
}
bool extend_past_safe_end(std::uint64_t now_ns, std::uint64_t,
                          std::uint64_t original_end_ns,
                          std::uint64_t safe_end_ns,
                          bool,
                          std::uint64_t* active_end_ns, void*) noexcept {
  if (now_ns == original_end_ns) *active_end_ns = safe_end_ns + 1U;
  return true;
}
bool extend_horizon_before_deadline(std::uint64_t, std::uint64_t,
                                    std::uint64_t, std::uint64_t safe_end_ns,
                                    bool, std::uint64_t* active_end_ns,
                                    void*) noexcept {
  *active_end_ns = safe_end_ns;
  return true;
}

DispatchStatus successful_dispatch(std::uint64_t, void*) noexcept {
  return DispatchStatus::Ok;
}

DispatchStatus test_dispatch(std::uint64_t event_key, void* raw) noexcept {
  auto* context = static_cast<DispatchContext*>(raw);
  if (context->count < 16) {
    context->seen[context->count] = event_key;
  }
  ++context->count;

  if (context->try_reentrant_run && event_key == 1) {
    context->nested_result = context->loop->run_until(
        context->loop->clock().now_ns(), 0, successful_dispatch, nullptr);
  }
  if (context->enqueue_current_from_one && event_key == 1) {
    EventToken token{};
    context->enqueue_status = context->loop->scheduler().schedule(
        context->loop->clock().now_ns(), -100, 3, &token);
  }
  if (context->fail_once_on_one && event_key == 1 && !context->failed_once) {
    context->failed_once = true;
    return DispatchStatus::Failed;
  }
  return DispatchStatus::Ok;
}

void test_no_event_advances_and_clock_regression() {
  DesLoop loop{3, 2};
  const RunResult result = loop.run_until(10, 0, successful_dispatch, nullptr);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 0,
         "empty loop succeeds with zero budget");
  expect(loop.clock().now_ns() == 10, "empty loop advances to end");
  const RunResult regression =
      loop.run_until(9, 1, successful_dispatch, nullptr);
  expect(regression.status == DesStatus::ClockRegression &&
             regression.events_dispatched == 0,
         "run_until regression rejected");
  expect(loop.clock().now_ns() == 10 && loop.scheduler().size() == 0,
         "clock regression preserves clock and heap");
}

void test_deadline_boundary_and_future_deferral() {
  DesLoop loop{0, 2};
  EventToken token{};
  expect(loop.scheduler().schedule(5, 0, 50, &token) == SchedulerStatus::Ok,
         "schedule boundary event");
  DispatchContext context{};
  context.loop = &loop;
  RunResult result = loop.run_until(4, 1, test_dispatch, &context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 0,
         "event after end is not dispatched");
  expect(loop.clock().now_ns() == 4 && loop.scheduler().size() == 1,
         "future deferral advances only to end and retains event");
  result = loop.run_until(5, 1, test_dispatch, &context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1,
         "event at exact end is dispatched");
  expect(loop.clock().now_ns() == 5 && context.count == 1 &&
             context.seen[0] == 50,
         "exact boundary dispatch state");
  expect(loop.scheduler().size() == 0, "exact boundary event consumed");
}

void test_zero_and_limited_event_budgets() {
  DesLoop zero_loop{0, 2};
  EventToken token{};
  expect(zero_loop.scheduler().schedule(0, 0, 1, &token) ==
             SchedulerStatus::Ok,
         "schedule zero-budget event");
  DispatchContext zero_context{};
  zero_context.loop = &zero_loop;
  RunResult result = zero_loop.run_until(2, 0, test_dispatch, &zero_context);
  expect(result.status == DesStatus::BudgetExhausted &&
             result.events_dispatched == 0,
         "zero budget with due event exhausts");
  expect(zero_loop.clock().now_ns() == 0 && zero_loop.scheduler().size() == 1,
         "zero budget leaves clock and event unchanged");
  result = zero_loop.run_until(0, 1, test_dispatch, &zero_context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1,
         "remaining event can run with budget");

  DesLoop loop{0, 3};
  DispatchContext context{};
  context.loop = &loop;
  for (std::uint64_t key = 1; key <= 3; ++key) {
    expect(loop.scheduler().schedule(1, 0, key, &token) == SchedulerStatus::Ok,
           "schedule bounded batch");
  }
  result = loop.run_until(2, 2, test_dispatch, &context);
  expect(result.status == DesStatus::BudgetExhausted &&
             result.events_dispatched == 2,
         "N budget stops before N+1");
  expect(loop.clock().now_ns() == 1 && loop.scheduler().size() == 1,
         "budget retains unpopped event at current deadline");
  result = loop.run_until(2, 1, test_dispatch, &context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1,
         "N+1 event completes in next bounded run");
  expect(context.count == 3 && context.seen[0] == 1 && context.seen[1] == 2 &&
             context.seen[2] == 3 && loop.clock().now_ns() == 2,
         "bounded event order and final end time");
}

void test_same_time_causal_delta_order() {
  DesLoop loop{0, 4};
  EventToken token{};
  expect(loop.scheduler().schedule(0, 0, 1, &token) == SchedulerStatus::Ok,
         "schedule first same-time event");
  expect(loop.scheduler().schedule(0, 1, 2, &token) == SchedulerStatus::Ok,
         "schedule remaining current-delta event");
  DispatchContext context{};
  context.loop = &loop;
  context.enqueue_current_from_one = true;
  const RunResult result = loop.run_until(0, 3, test_dispatch, &context);
  expect(context.enqueue_status == SchedulerStatus::Ok,
         "callback schedules same-time causal event");
  expect(result.status == DesStatus::Ok && result.events_dispatched == 3,
         "causal event run completes");
  expect(context.count == 3 && context.seen[0] == 1 && context.seen[1] == 2 &&
             context.seen[2] == 3,
         "remaining delta zero event precedes callback-created delta one");
  expect(loop.clock().now_ns() == 0, "same-time run does not change clock");
}

void test_dispatch_failure_is_consumed_without_replay() {
  DesLoop loop{0, 2};
  EventToken token{};
  expect(loop.scheduler().schedule(5, 0, 1, &token) == SchedulerStatus::Ok,
         "schedule callback failure event");
  expect(loop.scheduler().schedule(5, 1, 2, &token) == SchedulerStatus::Ok,
         "schedule event after failure");
  DispatchContext context{};
  context.loop = &loop;
  context.fail_once_on_one = true;
  RunResult result = loop.run_until(5, 2, test_dispatch, &context);
  expect(result.status == DesStatus::DispatchFailed &&
             result.events_dispatched == 1,
         "dispatcher failure counted and reported");
  expect(loop.clock().now_ns() == 5 && loop.scheduler().size() == 1,
         "dispatcher failure leaves clock at deadline and retains other event");
  result = loop.run_until(5, 2, test_dispatch, &context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1,
         "second run consumes remaining event");
  expect(context.count == 2 && context.seen[0] == 1 && context.seen[1] == 2,
         "failed event is not replayed");
}

void test_stale_deadline_detection_and_recovery() {
  DesLoop loop{0, 1};
  EventToken token{};
  expect(loop.scheduler().schedule(4, 0, 9, &token) == SchedulerStatus::Ok,
         "schedule stale deadline");
  expect(uim::sim::VirtualClockTestAccess::advance_to(loop.clock(), 5) ==
             uim::sim::ClockStatus::Ok,
         "test moves injected time past pending deadline");
  DispatchContext context{};
  context.loop = &loop;
  const RunResult stale = loop.run_until(6, 1, test_dispatch, &context);
  expect(stale.status == DesStatus::StaleEvent &&
             stale.events_dispatched == 0,
         "stale event reported");
  expect(loop.clock().now_ns() == 5 && loop.scheduler().size() == 1 &&
             context.count == 0,
         "stale event is not popped or clock regressed");
  expect(loop.scheduler().cancel(token) == SchedulerStatus::Ok,
         "caller cancels stale event");
  const RunResult recovered =
      loop.run_until(6, 1, test_dispatch, &context);
  expect(recovered.status == DesStatus::Ok &&
             recovered.events_dispatched == 0 && loop.clock().now_ns() == 6,
         "loop recovers after explicit stale-event cancellation");
}

void test_reentrancy_and_invalid_dispatcher() {
  DesLoop loop{0, 1};
  EventToken token{};
  expect(loop.scheduler().schedule(0, 0, 1, &token) == SchedulerStatus::Ok,
         "schedule reentrancy event");
  const RunResult invalid = loop.run_until(0, 1, nullptr, nullptr);
  expect(invalid.status == DesStatus::InvalidArgument &&
             loop.scheduler().size() == 1,
         "null dispatcher rejected without consuming event");
  DispatchContext context{};
  context.loop = &loop;
  context.try_reentrant_run = true;
  const RunResult result = loop.run_until(0, 1, test_dispatch, &context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1,
         "outer loop finishes after guarded nested attempt");
  expect(context.nested_result.status == DesStatus::ReentrantCall &&
             context.nested_result.events_dispatched == 0,
         "recursive run is rejected without mutation");
}

void test_uint64_max_deadline() {
  const std::uint64_t maximum = std::numeric_limits<std::uint64_t>::max();
  DesLoop loop{maximum - 1, 1};
  EventToken token{};
  expect(loop.scheduler().schedule(maximum, 0, 99, &token) ==
             SchedulerStatus::Ok,
         "schedule maximum time");
  DispatchContext context{};
  context.loop = &loop;
  const RunResult result = loop.run_until(maximum, 1, test_dispatch, &context);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1,
         "maximum timestamp dispatches once");
  expect(loop.clock().now_ns() == maximum && context.seen[0] == 99,
         "maximum timestamp has no arithmetic wrap");
}

void test_interrupt_preserves_next_event() {
  DesLoop loop{0, 2};
  EventToken first{}, second{};
  expect(loop.scheduler().schedule(5, 0, 50, &first) == SchedulerStatus::Ok,
         "schedule first interrupt test event");
  expect(loop.scheduler().schedule(10, 0, 100, &second) == SchedulerStatus::Ok,
         "schedule second interrupt test event");
  DispatchContext dispatched{};
  BoundaryContext boundary{5};
  auto result = loop.run_until(20, 2, test_dispatch, &dispatched,
                              interrupt_at_boundary, &boundary);
  expect(result.status == DesStatus::Interrupted &&
             result.events_dispatched == 1 && loop.clock().now_ns() == 5,
         "interrupt occurs between timestamps");
  expect(loop.scheduler().size() == 1,
         "interrupt preserves undispatched event");
  boundary.stop_at = 20;
  result = loop.run_until(20, 2, test_dispatch, &dispatched,
                          interrupt_at_boundary, &boundary);
  expect(result.status == DesStatus::Ok && result.events_dispatched == 1 &&
             dispatched.seen[1] == 100 && loop.clock().now_ns() == 20,
         "resume dispatches preserved event and reaches original end");
}

void test_control_can_extend_only_to_safe_end() {
  DesLoop resumed{0, 2};
  EventToken resumed_event{};
  expect(resumed.scheduler().schedule(15, 0, 15, &resumed_event) ==
             SchedulerStatus::Ok,
         "schedule event newly included by resumed horizon");
  DispatchContext resumed_context{};
  resumed_context.loop = &resumed;
  const RunResult resumed_result = resumed.run_until(
      10, 2, test_dispatch, &resumed_context,
      extend_horizon_before_deadline, nullptr, 20);
  expect(resumed_result.status == DesStatus::Ok &&
             resumed_result.events_dispatched == 1 &&
             resumed_context.count == 1 && resumed_context.seen[0] == 15 &&
             resumed.clock().now_ns() == 20 && resumed.scheduler().size() == 0,
         "horizon extension dispatches newly due event before clock advance");

  DesLoop loop{0, 2};
  EventToken token{};
  expect(loop.scheduler().schedule(15, 0, 15, &token) == SchedulerStatus::Ok,
         "schedule event after run target");
  DispatchContext context{};
  context.loop = &loop;
  const RunResult result = loop.run_until(10, 2, test_dispatch, &context,
      extend_to_safe_end, nullptr, 20);
  expect(result.status == DesStatus::Ok && context.count == 1 &&
             loop.clock().now_ns() == 20,
         "interactive horizon extends across original target");

  DesLoop capped{0, 1};
  EventToken pending{};
  expect(capped.scheduler().schedule(15, 0, 15, &pending) == SchedulerStatus::Ok,
         "schedule event beyond allowed control horizon");
  const RunResult rejected = capped.run_until(10, 1, test_dispatch, &context,
      extend_past_safe_end, nullptr, 20);
  expect(rejected.status == DesStatus::InvalidArgument &&
             capped.clock().now_ns() == 10 && capped.scheduler().size() == 1,
         "interactive horizon cannot cross safe end");
}

}  // namespace

int main() {
  test_no_event_advances_and_clock_regression();
  test_deadline_boundary_and_future_deferral();
  test_zero_and_limited_event_budgets();
  test_same_time_causal_delta_order();
  test_dispatch_failure_is_consumed_without_replay();
  test_stale_deadline_detection_and_recovery();
  test_reentrancy_and_invalid_dispatcher();
  test_uint64_max_deadline();
  test_interrupt_preserves_next_event();
  test_control_can_extend_only_to_safe_end();
  if (failures != 0) {
    std::cerr << failures << " assertion(s) failed\n";
    return 1;
  }
  std::cout << "DesLoop tests passed\n";
  return 0;
}
