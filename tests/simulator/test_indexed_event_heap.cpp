#include "indexed_event_heap.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace uim::sim {

class IndexedEventHeapTestAccess final {
 public:
  static void set_generation(IndexedEventHeap& heap, EventToken& token,
                             std::uint64_t generation) noexcept {
    heap.slots_[token.slot_index].generation = generation;
    token.generation = generation;
  }

  static bool fixed_storage(const IndexedEventHeap& heap) noexcept {
    return heap.slots_.size() == heap.capacity() &&
           heap.heap_.size() == heap.capacity() &&
           heap.free_slots_.size() == heap.capacity();
  }

  static std::size_t aggregate_overflow_capacity() noexcept {
    return std::numeric_limits<std::size_t>::max() /
           sizeof(IndexedEventHeap::Slot);
  }
};

}  // namespace uim::sim

namespace {

using uim::sim::EventOrderKey;
using uim::sim::EventToken;
using uim::sim::HeapStatus;
using uim::sim::IndexedEvent;
using uim::sim::IndexedEventHeap;

int failures = 0;

void expect(bool condition, const char* name) {
  if (!condition) {
    std::cerr << "FAIL: " << name << '\n';
    ++failures;
  }
}

EventOrderKey key(std::uint64_t time, std::uint64_t delta,
                  std::int32_t priority, std::uint64_t sequence) {
  return EventOrderKey{time, delta, priority, sequence};
}

void test_capacity_boundaries_and_empty_outputs() {
  IndexedEventHeap zero{0};
  EventToken unchanged{77, 88};
  expect(zero.capacity() == 0 && zero.size() == 0, "zero capacity");
  expect(zero.schedule(key(0, 0, 0, 1), 1, &unchanged) == HeapStatus::Full,
         "zero capacity rejects schedule");
  expect(unchanged.slot_index == 77 && unchanged.generation == 88,
         "zero capacity preserves token output");
  IndexedEvent empty_event{key(9, 8, 7, 6), 5};
  expect(zero.peek(&empty_event) == HeapStatus::Empty, "zero heap peek empty");
  expect(empty_event.event_key == 5 && empty_event.order_key.time_ns == 9,
         "empty peek preserves event output");
  expect(zero.pop(&empty_event) == HeapStatus::Empty, "zero heap pop empty");
  expect(zero.schedule(key(0, 0, 0, 1), 1, nullptr) ==
             HeapStatus::InvalidArgument,
         "null schedule output");
  expect(zero.peek(nullptr) == HeapStatus::InvalidArgument,
         "null peek output");
  expect(zero.pop(nullptr) == HeapStatus::InvalidArgument,
         "null pop output");

  IndexedEventHeap one{1};
  EventToken first{};
  expect(one.schedule(key(1, 0, 0, 1), 11, &first) == HeapStatus::Ok,
         "one capacity first schedule");
  EventToken full_output{31, 41};
  expect(one.schedule(key(2, 0, 0, 2), 22, &full_output) == HeapStatus::Full,
         "one capacity rejects second item");
  expect(full_output.slot_index == 31 && full_output.generation == 41,
         "full preserves token output");

  IndexedEventHeap many{4};
  EventToken tokens[4]{};
  for (std::size_t i = 0; i < 4; ++i) {
    expect(many.schedule(key(i, 0, 0, i + 1), i, &tokens[i]) == HeapStatus::Ok,
           "N capacity schedule");
  }
  expect(many.capacity() == 4 && many.size() == 4, "N capacity full");
  expect(many.schedule(key(5, 0, 0, 6), 5, &full_output) == HeapStatus::Full,
         "N+1 rejected");
  expect(uim::sim::IndexedEventHeapTestAccess::fixed_storage(many),
         "backing storage remains fixed");
  expect(many.cancel(tokens[0]) == HeapStatus::Ok, "cancel frees slot");
  EventToken reused{};
  expect(many.schedule(key(6, 0, 0, 7), 6, &reused) == HeapStatus::Ok,
         "reuse fixed slot");
  expect(uim::sim::IndexedEventHeapTestAccess::fixed_storage(many),
         "reuse does not grow storage");
}

void test_full_lexicographic_order_and_fifo() {
  IndexedEventHeap heap{8};
  EventToken token{};
  expect(heap.schedule(key(2, 1, 0, 1), 31, &token) == HeapStatus::Ok,
         "insert later delta");
  expect(heap.schedule(key(2, 0, 3, 1), 21, &token) == HeapStatus::Ok,
         "insert higher priority value");
  expect(heap.schedule(key(2, 0, 1, 5), 15, &token) == HeapStatus::Ok,
         "insert priority tie later sequence");
  expect(heap.schedule(key(1, 9, 9, 9), 9, &token) == HeapStatus::Ok,
         "insert earlier timestamp");
  expect(heap.schedule(key(2, 0, 1, 2), 12, &token) == HeapStatus::Ok,
         "insert priority tie earlier sequence");
  expect(heap.schedule(key(2, 0, -1, 7), 7, &token) == HeapStatus::Ok,
         "insert lower numeric priority");

  const std::uint64_t expected[] = {9, 7, 12, 15, 21, 31};
  for (std::uint64_t event_key : expected) {
    IndexedEvent event{};
    expect(heap.peek(&event) == HeapStatus::Ok, "peek ordered event");
    expect(event.event_key == event_key, "lexicographic/FIFO order");
    expect(heap.pop(&event) == HeapStatus::Ok, "pop ordered event");
    expect(event.event_key == event_key, "pop returned ordered event");
  }
  expect(heap.pop(nullptr) == HeapStatus::InvalidArgument,
         "invalid output checked before empty state");
  IndexedEvent event{};
  expect(heap.pop(&event) == HeapStatus::Empty, "empty after ordered drain");
}

void test_atomic_reschedule_and_stale_handles() {
  IndexedEventHeap heap{3};
  EventToken a{}, b{}, c{};
  expect(heap.schedule(key(50, 0, 0, 1), 100, &a) == HeapStatus::Ok,
         "schedule A");
  expect(heap.schedule(key(30, 0, 0, 2), 200, &b) == HeapStatus::Ok,
         "schedule B");
  expect(heap.schedule(key(40, 0, 0, 3), 300, &c) == HeapStatus::Ok,
         "schedule C");

  expect(heap.reschedule(a, key(10, 0, 0, 4), 110) == HeapStatus::Ok,
         "reschedule up with payload replacement");
  IndexedEvent event{};
  expect(heap.peek(&event) == HeapStatus::Ok && event.event_key == 110,
         "reschedule up changes event key");
  expect(heap.reschedule(c, key(60, 0, 0, 5), 310) == HeapStatus::Ok,
         "reschedule down");
  expect(heap.peek(&event) == HeapStatus::Ok && event.event_key == 110,
         "reschedule down preserves earlier root");
  expect(heap.cancel(a) == HeapStatus::Ok, "same token remains valid after reschedule");
  expect(heap.pop(&event) == HeapStatus::Ok && event.event_key == 200,
         "reschedule heap index repaired");
  expect(heap.pop(&event) == HeapStatus::Ok && event.event_key == 310,
         "downward reschedule ordering");

  expect(heap.cancel(c) == HeapStatus::InvalidHandle,
         "popped token is stale");
  expect(heap.reschedule(c, key(0, 0, 0, 0), 999) == HeapStatus::InvalidHandle,
         "stale reschedule rejected");
  expect(heap.cancel(b) == HeapStatus::InvalidHandle, "cancelled token stale");

  EventToken old_token{}, new_token{};
  expect(heap.schedule(key(1, 0, 0, 1), 1, &old_token) == HeapStatus::Ok,
         "schedule before pop reuse");
  expect(heap.pop(&event) == HeapStatus::Ok, "pop before slot reuse");
  expect(heap.schedule(key(2, 0, 0, 2), 2, &new_token) == HeapStatus::Ok,
         "schedule after slot reuse");
  expect(heap.cancel(old_token) == HeapStatus::InvalidHandle,
         "old generation cannot cancel reused slot");
  IndexedEvent before{};
  expect(heap.peek(&before) == HeapStatus::Ok && before.event_key == 2,
         "old token rejection preserves new event");
  expect(heap.cancel(new_token) == HeapStatus::Ok, "cancel current generation");
  expect(heap.cancel(new_token) == HeapStatus::InvalidHandle,
         "duplicate cancel rejected");
}

void test_generation_exhaustion_and_overflow() {
  IndexedEventHeap heap{1};
  EventToken token{};
  expect(heap.schedule(key(1, 0, 0, 1), 1, &token) == HeapStatus::Ok,
         "schedule for generation exhaustion");
  uim::sim::IndexedEventHeapTestAccess::set_generation(
      heap, token, std::numeric_limits<std::uint64_t>::max());
  expect(heap.cancel(token) == HeapStatus::Ok,
         "final generation can be retired");
  EventToken unchanged{42, 43};
  expect(heap.schedule(key(2, 0, 0, 2), 2, &unchanged) ==
             HeapStatus::GenerationExhausted,
         "generation never wraps");
  expect(unchanged.slot_index == 42 && unchanged.generation == 43,
         "generation exhaustion preserves output");

  bool overflow_rejected = false;
  try {
    IndexedEventHeap impossible{std::numeric_limits<std::size_t>::max()};
  } catch (const std::length_error&) {
    overflow_rejected = true;
  }
  expect(overflow_rejected, "capacity byte overflow rejected at creation");

  bool aggregate_overflow_rejected = false;
  try {
    IndexedEventHeap impossible_total{
        uim::sim::IndexedEventHeapTestAccess::aggregate_overflow_capacity()};
  } catch (const std::length_error&) {
    aggregate_overflow_rejected = true;
  }
  expect(aggregate_overflow_rejected,
         "aggregate backing storage overflow rejected at creation");
}

}  // namespace

int main() {
  test_capacity_boundaries_and_empty_outputs();
  test_full_lexicographic_order_and_fifo();
  test_atomic_reschedule_and_stale_handles();
  test_generation_exhaustion_and_overflow();
  if (failures != 0) {
    std::cerr << failures << " assertion(s) failed\n";
    return 1;
  }
  std::cout << "IndexedEventHeap tests passed\n";
  return 0;
}
