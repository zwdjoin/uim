#include "indexed_event_heap.hpp"

#include <limits>
#include <stdexcept>

namespace uim::sim {

IndexedEventHeap::IndexedEventHeap(std::size_t capacity)
    : slots_([capacity] {
        const std::size_t max_size =
            std::numeric_limits<std::size_t>::max();
        if (capacity > max_size / sizeof(Slot) ||
            capacity > max_size / sizeof(std::size_t)) {
          throw std::length_error("IndexedEventHeap capacity overflow");
        }
        const std::size_t slot_bytes = capacity * sizeof(Slot);
        const std::size_t index_bytes = capacity * sizeof(std::size_t);
        if (index_bytes > (max_size - slot_bytes) / 2) {
          throw std::length_error("IndexedEventHeap total storage overflow");
        }
        return capacity;
      }()),
      heap_(capacity),
      free_slots_(capacity),
      free_size_(capacity) {
  if (capacity > slots_.max_size() || capacity > heap_.max_size() ||
      capacity > free_slots_.max_size()) {
    throw std::length_error("IndexedEventHeap capacity exceeds max_size");
  }
  for (std::size_t i = 0; i < capacity; ++i) {
    free_slots_[i] = capacity - i - 1;
  }
}

std::uint64_t IndexedEventHeap::backing_storage_bytes() const noexcept {
  return static_cast<std::uint64_t>(slots_.capacity()) *
             static_cast<std::uint64_t>(sizeof(Slot)) +
         static_cast<std::uint64_t>(heap_.capacity()) *
             static_cast<std::uint64_t>(sizeof(std::size_t)) +
         static_cast<std::uint64_t>(free_slots_.capacity()) *
             static_cast<std::uint64_t>(sizeof(std::size_t));
}

HeapStatus IndexedEventHeap::schedule(const EventOrderKey& order_key,
                                      std::uint64_t event_key,
                                      EventToken* out_token) noexcept {
  if (out_token == nullptr) {
    return HeapStatus::InvalidArgument;
  }
  if (heap_size_ == capacity()) {
    return HeapStatus::Full;
  }
  if (free_size_ == 0) {
    return exhausted_slots_ != 0 ? HeapStatus::GenerationExhausted
                                 : HeapStatus::Full;
  }

  const std::size_t slot_index = free_slots_[free_size_ - 1];
  Slot& slot = slots_[slot_index];
  slot.order_key = order_key;
  slot.event_key = event_key;
  slot.heap_position = heap_size_;
  slot.active = true;
  heap_[heap_size_] = slot_index;
  ++heap_size_;
  --free_size_;
  sift_up(slot.heap_position);
  *out_token = EventToken{slot_index, slot.generation};
  return HeapStatus::Ok;
}

HeapStatus IndexedEventHeap::reschedule(EventToken token,
                                        const EventOrderKey& order_key,
                                        std::uint64_t event_key) noexcept {
  if (!valid(token)) {
    return HeapStatus::InvalidHandle;
  }
  Slot& slot = slots_[token.slot_index];
  slot.order_key = order_key;
  slot.event_key = event_key;
  restore_heap(slot.heap_position);
  return HeapStatus::Ok;
}

HeapStatus IndexedEventHeap::cancel(EventToken token) noexcept {
  if (!valid(token)) {
    return HeapStatus::InvalidHandle;
  }
  const std::size_t slot_index = token.slot_index;
  (void)remove_heap_position(slots_[slot_index].heap_position);
  release_slot(slot_index);
  return HeapStatus::Ok;
}

HeapStatus IndexedEventHeap::peek(IndexedEvent* out_event) const noexcept {
  if (out_event == nullptr) {
    return HeapStatus::InvalidArgument;
  }
  if (heap_size_ == 0) {
    return HeapStatus::Empty;
  }
  const Slot& slot = slots_[heap_[0]];
  *out_event = IndexedEvent{slot.order_key, slot.event_key};
  return HeapStatus::Ok;
}

HeapStatus IndexedEventHeap::pop(IndexedEvent* out_event) noexcept {
  if (out_event == nullptr) {
    return HeapStatus::InvalidArgument;
  }
  if (heap_size_ == 0) {
    return HeapStatus::Empty;
  }
  const std::size_t slot_index = heap_[0];
  const Slot& slot = slots_[slot_index];
  *out_event = IndexedEvent{slot.order_key, slot.event_key};
  (void)remove_heap_position(0);
  release_slot(slot_index);
  return HeapStatus::Ok;
}

bool IndexedEventHeap::less(const Slot& left, const Slot& right) noexcept {
  if (left.order_key.time_ns != right.order_key.time_ns) {
    return left.order_key.time_ns < right.order_key.time_ns;
  }
  if (left.order_key.delta_cycle != right.order_key.delta_cycle) {
    return left.order_key.delta_cycle < right.order_key.delta_cycle;
  }
  if (left.order_key.priority != right.order_key.priority) {
    return left.order_key.priority < right.order_key.priority;
  }
  return left.order_key.scheduler_sequence <
         right.order_key.scheduler_sequence;
}

bool IndexedEventHeap::valid(EventToken token) const noexcept {
  return token.slot_index < slots_.size() &&
         slots_[token.slot_index].active &&
         slots_[token.slot_index].generation == token.generation;
}

void IndexedEventHeap::swap_positions(std::size_t left,
                                      std::size_t right) noexcept {
  const std::size_t left_slot = heap_[left];
  const std::size_t right_slot = heap_[right];
  heap_[left] = right_slot;
  heap_[right] = left_slot;
  slots_[left_slot].heap_position = right;
  slots_[right_slot].heap_position = left;
}

void IndexedEventHeap::sift_up(std::size_t position) noexcept {
  while (position > 0) {
    const std::size_t parent = (position - 1) / 2;
    if (!less(slots_[heap_[position]], slots_[heap_[parent]])) {
      break;
    }
    swap_positions(position, parent);
    position = parent;
  }
}

void IndexedEventHeap::sift_down(std::size_t position) noexcept {
  while (position < heap_size_ / 2) {
    const std::size_t left = position * 2 + 1;
    const std::size_t right = left + 1;
    std::size_t smallest = left;
    if (right < heap_size_ &&
        less(slots_[heap_[right]], slots_[heap_[left]])) {
      smallest = right;
    }
    if (!less(slots_[heap_[smallest]], slots_[heap_[position]])) {
      break;
    }
    swap_positions(position, smallest);
    position = smallest;
  }
}

void IndexedEventHeap::restore_heap(std::size_t position) noexcept {
  if (position > 0 && less(slots_[heap_[position]],
                            slots_[heap_[(position - 1) / 2]])) {
    sift_up(position);
  } else {
    sift_down(position);
  }
}

std::size_t IndexedEventHeap::remove_heap_position(
    std::size_t position) noexcept {
  const std::size_t removed_slot = heap_[position];
  --heap_size_;
  if (position != heap_size_) {
    heap_[position] = heap_[heap_size_];
    slots_[heap_[position]].heap_position = position;
    restore_heap(position);
  }
  return removed_slot;
}

void IndexedEventHeap::release_slot(std::size_t slot_index) noexcept {
  Slot& slot = slots_[slot_index];
  slot.active = false;
  slot.event_key = 0;
  if (slot.generation == std::numeric_limits<std::uint64_t>::max()) {
    slot.generation_exhausted = true;
    ++exhausted_slots_;
    return;
  }
  ++slot.generation;
  free_slots_[free_size_] = slot_index;
  ++free_size_;
}

}  // namespace uim::sim
