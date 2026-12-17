#include "clock_timer_hal.hpp"

#include <limits>
#include <stdexcept>

namespace uim::platforms::simulation {

SimulationClockTimerHal::SimulationClockTimerHal(
    uim::sim::VirtualClock& clock, uim::sim::EventScheduler& scheduler,
    std::size_t max_hosts)
    : clock_(clock), scheduler_(scheduler), slots_() {
  if (max_hosts > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
    throw std::length_error("HAL host capacity exceeds event key slot width");
  }
  slots_.resize(max_hosts);
}

SimulationClockTimerHal::~SimulationClockTimerHal() noexcept { disarm_all(); }

std::uint64_t SimulationClockTimerHal::owned_storage_bytes() const noexcept {
  return static_cast<std::uint64_t>(sizeof(*this)) +
      static_cast<std::uint64_t>(slots_.capacity()) *
          static_cast<std::uint64_t>(sizeof(Slot));
}

std::uint64_t SimulationClockTimerHal::now_ns() const noexcept {
  return clock_.now_ns();
}

ClockTimerStatus SimulationClockTimerHal::arm_wake(
    std::uint64_t deadline_ns, std::uint64_t owner_key,
    WakeToken* out_token) noexcept {
  if (out_token == nullptr) {
    return ClockTimerStatus::InvalidArgument;
  }
  std::size_t slot_index = find_owner(owner_key);
  const bool existing_owner = slot_index != slots_.size();
  if (!existing_owner) {
    slot_index = find_free();
    if (slot_index == slots_.size()) {
      for (const Slot& candidate : slots_) {
        if (candidate.state == SlotState::Free &&
            candidate.generation == std::numeric_limits<std::uint32_t>::max()) {
          return ClockTimerStatus::GenerationExhausted;
        }
      }
      return ClockTimerStatus::Full;
    }
  }
  Slot& slot = slots_[slot_index];
  if (slot.state == SlotState::Faulted) {
    return ClockTimerStatus::Internal;
  }
  if (slot.generation == std::numeric_limits<std::uint32_t>::max()) {
    return ClockTimerStatus::GenerationExhausted;
  }
  const std::uint32_t next_generation = slot.generation + 1;
  const std::uint64_t event_key = encode_event_key(slot_index, next_generation);
  const bool update_armed = existing_owner && slot.state == SlotState::Armed;
  if (update_armed) {
    const uim::sim::SchedulerStatus status = scheduler_.reschedule(
        slot.scheduler_token, deadline_ns, 0, event_key);
    if (status != uim::sim::SchedulerStatus::Ok) {
      if (status == uim::sim::SchedulerStatus::InvalidHandle) {
        slot.state = SlotState::Faulted;
        return ClockTimerStatus::Internal;
      }
      return map_status(status);
    }
  } else {
    uim::sim::EventToken scheduler_token{};
    const uim::sim::SchedulerStatus status = scheduler_.schedule(
        deadline_ns, 0, event_key, &scheduler_token);
    if (status != uim::sim::SchedulerStatus::Ok) {
      return map_status(status);
    }
    slot.scheduler_token = scheduler_token;
  }

  slot.owner_key = owner_key;
  slot.generation = next_generation;
  slot.state = SlotState::Armed;
  out_token->slot_index = static_cast<std::uint32_t>(slot_index);
  out_token->generation = next_generation;
  return ClockTimerStatus::Ok;
}

ClockTimerStatus SimulationClockTimerHal::disarm_wake(
    std::uint64_t owner_key) noexcept {
  const std::size_t slot_index = find_owner(owner_key);
  if (slot_index == slots_.size()) {
    return ClockTimerStatus::Ok;
  }
  Slot& slot = slots_[slot_index];
  if (slot.state == SlotState::Faulted) {
    slot.scheduler_token = {};
    slot.state = SlotState::Free;
    slot.owner_key = 0;
    return ClockTimerStatus::Ok;
  }
  if (slot.state == SlotState::Armed) {
    const uim::sim::SchedulerStatus status = scheduler_.cancel(slot.scheduler_token);
    if (status == uim::sim::SchedulerStatus::InvalidHandle) {
      slot.state = SlotState::Faulted;
      return ClockTimerStatus::Internal;
    }
    if (status != uim::sim::SchedulerStatus::Ok) {
      return map_status(status);
    }
  }
  slot.scheduler_token = {};
  slot.state = SlotState::Free;
  slot.owner_key = 0;
  return ClockTimerStatus::Ok;
}

ClockTimerStatus SimulationClockTimerHal::consume_wake_event(
    std::uint64_t event_key, std::uint64_t* out_owner_key) noexcept {
  if (out_owner_key == nullptr) {
    return ClockTimerStatus::InvalidArgument;
  }
  const std::uint32_t slot_index = static_cast<std::uint32_t>(event_key >> 32);
  const std::uint32_t generation = static_cast<std::uint32_t>(event_key);
  if (slot_index >= slots_.size()) {
    return ClockTimerStatus::StaleEvent;
  }
  Slot& slot = slots_[slot_index];
  if (slot.state != SlotState::Armed || slot.generation != generation) {
    return ClockTimerStatus::StaleEvent;
  }
  *out_owner_key = slot.owner_key;
  slot.scheduler_token = {};
  slot.state = SlotState::Idle;
  return ClockTimerStatus::Ok;
}

std::size_t SimulationClockTimerHal::find_owner(
    std::uint64_t owner_key) const noexcept {
  for (std::size_t i = 0; i < slots_.size(); ++i) {
    if (slots_[i].state != SlotState::Free &&
        slots_[i].owner_key == owner_key) {
      return i;
    }
  }
  return slots_.size();
}

std::size_t SimulationClockTimerHal::find_free() const noexcept {
  for (std::size_t i = 0; i < slots_.size(); ++i) {
    if (slots_[i].state == SlotState::Free &&
        slots_[i].generation != std::numeric_limits<std::uint32_t>::max()) {
      return i;
    }
  }
  return slots_.size();
}

std::uint64_t SimulationClockTimerHal::encode_event_key(
    std::size_t slot_index, std::uint32_t generation) noexcept {
  return (static_cast<std::uint64_t>(slot_index) << 32) | generation;
}

ClockTimerStatus SimulationClockTimerHal::map_status(
    uim::sim::SchedulerStatus status) noexcept {
  switch (status) {
    case uim::sim::SchedulerStatus::Ok: return ClockTimerStatus::Ok;
    case uim::sim::SchedulerStatus::PastDeadline: return ClockTimerStatus::PastDeadline;
    case uim::sim::SchedulerStatus::DeltaExhausted: return ClockTimerStatus::DeltaExhausted;
    case uim::sim::SchedulerStatus::SequenceExhausted: return ClockTimerStatus::SequenceExhausted;
    case uim::sim::SchedulerStatus::Full: return ClockTimerStatus::Full;
    case uim::sim::SchedulerStatus::GenerationExhausted:
      return ClockTimerStatus::GenerationExhausted;
    case uim::sim::SchedulerStatus::InvalidHandle: return ClockTimerStatus::Internal;
    case uim::sim::SchedulerStatus::InvalidArgument:
    case uim::sim::SchedulerStatus::Empty:
    case uim::sim::SchedulerStatus::NotDue: return ClockTimerStatus::Internal;
  }
  return ClockTimerStatus::Internal;
}

void SimulationClockTimerHal::disarm_all() noexcept {
  for (Slot& slot : slots_) {
    if (slot.state == SlotState::Armed) {
      (void)scheduler_.cancel(slot.scheduler_token);
    }
    slot.state = SlotState::Free;
  }
}

}  // namespace uim::platforms::simulation
