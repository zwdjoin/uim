#ifndef UIM_SIM_INDEXED_EVENT_HEAP_HPP
#define UIM_SIM_INDEXED_EVENT_HEAP_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace uim::sim {

struct EventOrderKey {
  std::uint64_t time_ns;
  std::uint64_t delta_cycle;
  std::int32_t priority;
  std::uint64_t scheduler_sequence;
};

struct EventToken {
  std::size_t slot_index;
  std::uint64_t generation;
};

struct IndexedEvent {
  EventOrderKey order_key;
  std::uint64_t event_key;
};

enum class HeapStatus {
  Ok,
  Empty,
  Full,
  InvalidArgument,
  InvalidHandle,
  GenerationExhausted,
};

class IndexedEventHeapTestAccess;

class IndexedEventHeap final {
 public:
  // Construction throws std::length_error for unrepresentable capacity and
  // std::bad_alloc when the fixed backing storage cannot be allocated.
  explicit IndexedEventHeap(std::size_t capacity);
  IndexedEventHeap(const IndexedEventHeap&) = delete;
  IndexedEventHeap& operator=(const IndexedEventHeap&) = delete;
  IndexedEventHeap(IndexedEventHeap&&) = delete;
  IndexedEventHeap& operator=(IndexedEventHeap&&) = delete;

  [[nodiscard]] std::size_t capacity() const noexcept { return slots_.size(); }
  [[nodiscard]] std::size_t size() const noexcept { return heap_size_; }
  [[nodiscard]] std::uint64_t backing_storage_bytes() const noexcept;

  [[nodiscard]] HeapStatus schedule(const EventOrderKey& order_key,
                                    std::uint64_t event_key,
                                    EventToken* out_token) noexcept;
  [[nodiscard]] HeapStatus reschedule(EventToken token,
                                      const EventOrderKey& order_key,
                                      std::uint64_t event_key) noexcept;
  [[nodiscard]] HeapStatus cancel(EventToken token) noexcept;
  [[nodiscard]] HeapStatus peek(IndexedEvent* out_event) const noexcept;
  [[nodiscard]] HeapStatus pop(IndexedEvent* out_event) noexcept;

 private:
  struct Slot {
    EventOrderKey order_key{};
    std::uint64_t event_key = 0;
    std::uint64_t generation = 1;
    std::size_t heap_position = 0;
    bool active = false;
    bool generation_exhausted = false;
  };

  [[nodiscard]] static bool less(const Slot& left,
                                 const Slot& right) noexcept;
  [[nodiscard]] bool valid(EventToken token) const noexcept;
  void swap_positions(std::size_t left, std::size_t right) noexcept;
  void sift_up(std::size_t position) noexcept;
  void sift_down(std::size_t position) noexcept;
  void restore_heap(std::size_t position) noexcept;
  [[nodiscard]] std::size_t remove_heap_position(std::size_t position) noexcept;
  void release_slot(std::size_t slot_index) noexcept;

  std::vector<Slot> slots_;
  std::vector<std::size_t> heap_;
  std::vector<std::size_t> free_slots_;
  std::size_t heap_size_ = 0;
  std::size_t free_size_ = 0;
  std::size_t exhausted_slots_ = 0;

  friend class IndexedEventHeapTestAccess;
};

}  // namespace uim::sim

#endif  // UIM_SIM_INDEXED_EVENT_HEAP_HPP
