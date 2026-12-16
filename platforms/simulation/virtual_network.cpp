#include "virtual_network.hpp"

#include <limits>
#include <stdexcept>

namespace uim::platforms::simulation {
namespace {
constexpr std::uint64_t kNetworkKeyBit = UINT64_C(1) << 63U;
constexpr std::uint64_t kNetworkSlotMask = UINT64_C(0x7fffffff);
}

VirtualNetwork::VirtualNetwork(uim::sim::EventScheduler &scheduler,
                               std::uint64_t latency_ns,
                               std::size_t packet_capacity,
                               std::size_t endpoint_capacity,
                               std::uint64_t drop_every_n,
                               std::uint64_t duplicate_every_n,
                               std::uint64_t reorder_delay_ns)
    : scheduler_(scheduler), latency_ns_(latency_ns),
      drop_every_n_(drop_every_n), duplicate_every_n_(duplicate_every_n),
      reorder_delay_ns_(reorder_delay_ns),
      endpoint_capacity_(endpoint_capacity) {
  if (packet_capacity == 0U || packet_capacity > kNetworkSlotMask ||
      endpoint_capacity == 0U || endpoint_capacity >
          std::numeric_limits<std::size_t>::max() / endpoint_capacity)
    throw std::length_error("invalid virtual network capacity");
  packets_.resize(packet_capacity);
  endpoints_.reserve(endpoint_capacity);
  links_.resize(endpoint_capacity * endpoint_capacity, 0U);
}

bool VirtualNetwork::add_endpoint(std::uint64_t address,
                                  SimulationRuntimeHost *host) noexcept {
  if (address == 0U || host == nullptr || endpoints_.size() >= endpoint_capacity_ ||
      find_endpoint(address) != nullptr)
    return false;
  const std::size_t index = endpoints_.size();
  for (std::size_t i = 0U; i < index; ++i) {
    links_[index * endpoint_capacity_ + i] = 1U;
    links_[i * endpoint_capacity_ + index] = 1U;
  }
  links_[index * endpoint_capacity_ + index] = 1U;
  endpoints_.push_back(Endpoint{address, host});
  return true;
}

bool VirtualNetwork::set_link(std::uint64_t source, std::uint64_t destination,
                              bool connected) noexcept {
  std::size_t source_index = endpoints_.size();
  std::size_t destination_index = endpoints_.size();
  for (std::size_t i = 0U; i < endpoints_.size(); ++i) {
    if (endpoints_[i].address == source) source_index = i;
    if (endpoints_[i].address == destination) destination_index = i;
  }
  if (source_index == endpoints_.size() ||
      destination_index == endpoints_.size())
    return false;
  links_[source_index * endpoint_capacity_ + destination_index] =
      connected ? 1U : 0U;
  return true;
}

VirtualNetworkStatus VirtualNetwork::pump(
    const std::vector<SimulationRuntimeHost *> &hosts,
    std::uint64_t now_ns) noexcept {
  while (true) {
   bool progressed = false;
   const std::size_t round_start = next_host_;
   for (std::size_t offset = 0U; offset < hosts.size(); ++offset) {
    const std::size_t host_index = (round_start + offset) % hosts.size();
    SimulationRuntimeHost *host = hosts[host_index];
    if (host == nullptr || !host->messaging_enabled())
      continue;
    std::array<unsigned char, UIM_CORE_MESSAGE_MAX_FRAME_V1> frame{};
    uim_core_message_view_v1_t view{};
    view.struct_size = sizeof(view);
    view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
    std::uint64_t required = 0U;
    const uim_status_t peek = host->peek_message(&view, frame.data(), frame.size(),
                                                 &required);
    if (peek == UIM_CORE_RUNTIME_ERR_EMPTY)
      continue;
    if (peek != UIM_OK)
      return VirtualNetworkStatus::Internal;
    progressed = true;
    if (required > frame.size() || required < UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1)
      return VirtualNetworkStatus::Internal;
    uim_core_message_id_v1_t id{};
    id.source_address = view.source_address;
    id.session_generation = view.session_generation;
    id.sequence = view.sequence;
    id.reserved = 0U;
    SimulationRuntimeHost *source = find_endpoint(view.source_address);
    if (source != host)
      return VirtualNetworkStatus::Internal;
    if (find_endpoint(view.destination_address) == nullptr) {
      if (host->consume_message(&id) != UIM_OK)
        return VirtualNetworkStatus::Internal;
      next_host_ = (host_index + 1U) % hosts.size();
      if (frames_dropped_ != std::numeric_limits<std::uint64_t>::max())
        ++frames_dropped_;
      continue;
    }
    if (transmission_sequence_ == std::numeric_limits<std::uint64_t>::max())
      return VirtualNetworkStatus::Capacity;
    const std::uint64_t sequence = transmission_sequence_ + 1U;
    const bool drop = drop_every_n_ != 0U && sequence % drop_every_n_ == 0U;
    const bool duplicate = duplicate_every_n_ != 0U &&
                           sequence % duplicate_every_n_ == 0U;
    std::array<std::size_t, 2U> slot_indices{packets_.size(), packets_.size()};
    const std::size_t copies = duplicate && !drop ? 2U : (drop ? 0U : 1U);
    for (std::size_t copy = 0U; copy < copies; ++copy) {
      for (std::size_t i = 0U; i < packets_.size(); ++i) {
        bool already_selected = false;
        for (std::size_t j = 0U; j < copy; ++j)
          if (slot_indices[j] == i) already_selected = true;
        if (!packets_[i].active && !already_selected &&
            packets_[i].generation != std::numeric_limits<std::uint32_t>::max()) {
          slot_indices[copy] = i;
          break;
        }
      }
      if (slot_indices[copy] == packets_.size())
        return VirtualNetworkStatus::Capacity;
    }
    if (drop) {
      if (host->consume_message(&id) != UIM_OK)
        return VirtualNetworkStatus::Internal;
      next_host_ = (host_index + 1U) % hosts.size();
      transmission_sequence_ = sequence;
      if (frames_accepted_ != std::numeric_limits<std::uint64_t>::max())
        ++frames_accepted_;
      if (frames_dropped_ != std::numeric_limits<std::uint64_t>::max())
        ++frames_dropped_;
      continue;
    }
    if (latency_ns_ > std::numeric_limits<std::uint64_t>::max() - now_ns ||
        ((sequence & 1U) != 0U &&
         reorder_delay_ns_ > std::numeric_limits<std::uint64_t>::max() -
                                 now_ns - latency_ns_))
      return VirtualNetworkStatus::Capacity;
    const std::uint64_t delay = latency_ns_ +
        (((sequence & 1U) != 0U) ? reorder_delay_ns_ : 0U);
    std::array<uim::sim::EventToken, 2U> tokens{};
    std::size_t scheduled_count = 0U;
    for (std::size_t copy = 0U; copy < copies; ++copy) {
      Packet &packet = packets_[slot_indices[copy]];
      const std::uint32_t generation = packet.generation + 1U;
      packet.frame = frame;
      packet.size = static_cast<std::size_t>(required);
      packet.source = view.source_address;
      packet.destination = view.destination_address;
      const auto scheduled = scheduler_.schedule(
          now_ns + delay, 0, event_key(slot_indices[copy], generation),
          &tokens[copy]);
      const VirtualNetworkStatus scheduled_status = map_schedule(scheduled);
      if (scheduled_status != VirtualNetworkStatus::Ok) {
        for (std::size_t prior = 0U; prior < scheduled_count; ++prior)
          (void)scheduler_.cancel(tokens[prior]);
        return scheduled_status;
      }
      ++scheduled_count;
    }
    const uim_status_t consumed = host->consume_message(&id);
    if (consumed != UIM_OK) {
      for (std::size_t copy = 0U; copy < scheduled_count; ++copy)
        (void)scheduler_.cancel(tokens[copy]);
      return VirtualNetworkStatus::Internal;
    }
    transmission_sequence_ = sequence;
    next_host_ = (host_index + 1U) % hosts.size();
    for (std::size_t copy = 0U; copy < copies; ++copy) {
      Packet &packet = packets_[slot_indices[copy]];
      ++packet.generation;
      packet.token = tokens[copy];
      packet.active = true;
    }
    if (frames_accepted_ != std::numeric_limits<std::uint64_t>::max())
      ++frames_accepted_;
    if (duplicate && duplicate_copies_ !=
                         std::numeric_limits<std::uint64_t>::max())
      ++duplicate_copies_;
   }
   if (!progressed)
     break;
  }
  return VirtualNetworkStatus::Ok;
}

VirtualNetworkStatus VirtualNetwork::dispatch(std::uint64_t key) noexcept {
  if ((key & kNetworkKeyBit) == 0U)
    return VirtualNetworkStatus::InvalidArgument;
  const std::size_t index = static_cast<std::size_t>((key >> 32U) & kNetworkSlotMask);
  const std::uint32_t generation = static_cast<std::uint32_t>(key);
  if (index >= packets_.size())
    return VirtualNetworkStatus::InvalidArgument;
  Packet &packet = packets_[index];
  if (!packet.active || packet.generation != generation)
    return VirtualNetworkStatus::InvalidArgument;
  SimulationRuntimeHost *destination = find_endpoint(packet.destination);
  if (destination == nullptr || !link_connected(packet.source, packet.destination) ||
      destination->deliver_message(packet.frame.data(), packet.size) != UIM_OK) {
    if (frames_dropped_ != std::numeric_limits<std::uint64_t>::max())
      ++frames_dropped_;
  } else if (frames_delivered_ != std::numeric_limits<std::uint64_t>::max()) {
    ++frames_delivered_;
  }
  packet.active = false;
  packet.size = 0U;
  packet.token = {};
  return VirtualNetworkStatus::Ok;
}

VirtualNetworkMetrics VirtualNetwork::metrics() const noexcept {
  std::size_t pending = 0U;
  for (const Packet &packet : packets_)
    if (packet.active) ++pending;
  return VirtualNetworkMetrics{frames_accepted_, frames_delivered_,
                               frames_dropped_, duplicate_copies_,
                               transmission_sequence_, pending};
}

bool VirtualNetwork::empty() const noexcept {
  for (const Packet &packet : packets_)
    if (packet.active) return false;
  return true;
}

SimulationRuntimeHost *VirtualNetwork::find_endpoint(
    std::uint64_t address) const noexcept {
  for (const Endpoint &endpoint : endpoints_)
    if (endpoint.address == address) return endpoint.host;
  return nullptr;
}

bool VirtualNetwork::link_connected(std::uint64_t source,
                                    std::uint64_t destination) const noexcept {
  std::size_t source_index = endpoints_.size();
  std::size_t destination_index = endpoints_.size();
  for (std::size_t i = 0U; i < endpoints_.size(); ++i) {
    if (endpoints_[i].address == source) source_index = i;
    if (endpoints_[i].address == destination) destination_index = i;
  }
  return source_index < endpoints_.size() &&
         destination_index < endpoints_.size() &&
         links_[source_index * endpoint_capacity_ + destination_index] != 0U;
}

std::uint64_t VirtualNetwork::event_key(std::size_t index,
                                        std::uint32_t generation) noexcept {
  return kNetworkKeyBit | (static_cast<std::uint64_t>(index) << 32U) |
         static_cast<std::uint64_t>(generation);
}

VirtualNetworkStatus VirtualNetwork::map_schedule(
    uim::sim::SchedulerStatus status) const noexcept {
  return status == uim::sim::SchedulerStatus::Ok
             ? VirtualNetworkStatus::Ok
             : status == uim::sim::SchedulerStatus::Full
                   ? VirtualNetworkStatus::Capacity
                   : VirtualNetworkStatus::Internal;
}

} // namespace uim::platforms::simulation
