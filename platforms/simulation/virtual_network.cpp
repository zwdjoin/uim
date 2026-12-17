#include "virtual_network.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <vector>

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
  free_slots_.resize(packet_capacity);
  free_slot_count_ = packet_capacity;
  for (std::size_t i = 0U; i < packet_capacity; ++i)
    free_slots_[i] = packet_capacity - i - 1U;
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
  endpoints_.push_back(Endpoint{address, host, true});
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

bool VirtualNetwork::set_endpoint_online(std::uint64_t address,
                                         bool online) noexcept {
  for (Endpoint &endpoint : endpoints_) {
    if (endpoint.address == address) {
      endpoint.online = online;
      return true;
    }
  }
  return false;
}

bool VirtualNetwork::endpoint_online(std::uint64_t address) const noexcept {
  for (const Endpoint &endpoint : endpoints_)
    if (endpoint.address == address) return endpoint.online;
  return false;
}

void VirtualNetwork::clear_links() noexcept {
  std::fill(links_.begin(), links_.end(), 0U);
}

std::size_t VirtualNetwork::direct_peer_count(
    std::uint64_t address) const noexcept {
  std::size_t source_index = endpoints_.size();
  for (std::size_t i = 0U; i < endpoints_.size(); ++i)
    if (endpoints_[i].address == address) {
      source_index = i;
      break;
    }
  if (source_index == endpoints_.size() || !endpoints_[source_index].online)
    return 0U;
  std::size_t count = 0U;
  for (std::size_t i = 0U; i < endpoints_.size(); ++i)
    if (i != source_index && endpoints_[i].online &&
        links_[source_index * endpoint_capacity_ + i] != 0U)
      ++count;
  return count;
}

std::uint64_t VirtualNetwork::owned_storage_bytes() const noexcept {
  const auto add = [](std::uint64_t *total, std::uint64_t amount) {
    if (amount > std::numeric_limits<std::uint64_t>::max() - *total)
      *total = std::numeric_limits<std::uint64_t>::max();
    else
      *total += amount;
  };
  std::uint64_t total = static_cast<std::uint64_t>(sizeof(*this));
  add(&total, static_cast<std::uint64_t>(endpoints_.capacity()) *
                  static_cast<std::uint64_t>(sizeof(Endpoint)));
  add(&total, static_cast<std::uint64_t>(links_.capacity()));
  add(&total, static_cast<std::uint64_t>(packets_.capacity()) *
                  static_cast<std::uint64_t>(sizeof(Packet)));
  add(&total, static_cast<std::uint64_t>(free_slots_.capacity()) *
                  static_cast<std::uint64_t>(sizeof(std::size_t)));
  return total;
}

VirtualNetworkStatus VirtualNetwork::pump(
    const std::vector<SimulationRuntimeHost *> &hosts,
    std::uint64_t now_ns) noexcept {
  if (hosts.empty()) return VirtualNetworkStatus::Ok;
  while (true) {
    bool progressed = false;
    const std::size_t round_start = next_host_;
    for (std::size_t offset = 0U; offset < hosts.size(); ++offset) {
      const std::size_t host_index = (round_start + offset) % hosts.size();
      SimulationRuntimeHost *host = hosts[host_index];
      if (host == nullptr || !host->messaging_enabled()) continue;
      std::array<unsigned char, UIM_CORE_MESSAGE_MAX_FRAME_V1> frame{};
      uim_core_message_view_v1_t view{};
      view.struct_size = sizeof(view);
      view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
      std::uint64_t required = 0U;
      const uim_status_t peek = host->peek_message(
          &view, frame.data(), frame.size(), &required);
      if (peek == UIM_CORE_RUNTIME_ERR_EMPTY) continue;
      if (peek != UIM_OK || required > frame.size() ||
          required < UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1)
        return VirtualNetworkStatus::Internal;
      if (!host_online(host)) {
        uim_core_message_id_v1_t id{};
        id.source_address = view.source_address;
        id.session_generation = view.session_generation;
        id.sequence = view.sequence;
        if (host->consume_message(&id) != UIM_OK)
          return VirtualNetworkStatus::Internal;
        if (frames_accepted_ != std::numeric_limits<std::uint64_t>::max())
          ++frames_accepted_;
        if (frames_dropped_ != std::numeric_limits<std::uint64_t>::max())
          ++frames_dropped_;
        progressed = true;
        next_host_ = (host_index + 1U) % hosts.size();
        continue;
      }
      progressed = true;
      uim_core_message_id_v1_t id{};
      id.source_address = view.source_address;
      id.session_generation = view.session_generation;
      id.sequence = view.sequence;
      const std::uint64_t source_address = view.source_address;
      const bool broadcast = view.destination_address ==
                             UIM_CORE_MESSAGE_BROADCAST_ADDRESS;
      if (find_endpoint(source_address) != host)
        return VirtualNetworkStatus::Internal;
      std::vector<std::uint64_t> recipients;
      std::vector<std::size_t> slots;
      std::vector<uim::sim::EventToken> tokens;
      try {
        recipients.reserve(broadcast ? endpoints_.size() : 1U);
        if (broadcast) {
          for (const Endpoint &endpoint : endpoints_)
            if (endpoint.address != source_address &&
                link_connected(source_address, endpoint.address))
              recipients.push_back(endpoint.address);
        } else if (find_endpoint(view.destination_address) != nullptr) {
          recipients.push_back(view.destination_address);
        }
      } catch (...) {
        return VirtualNetworkStatus::Capacity;
      }
      if (!broadcast && recipients.empty()) {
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
      if (drop || recipients.empty()) {
        if (host->consume_message(&id) != UIM_OK)
          return VirtualNetworkStatus::Internal;
        next_host_ = (host_index + 1U) % hosts.size();
        transmission_sequence_ = sequence;
        if (frames_accepted_ != std::numeric_limits<std::uint64_t>::max())
          ++frames_accepted_;
        if (drop && frames_dropped_ != std::numeric_limits<std::uint64_t>::max())
          ++frames_dropped_;
        continue;
      }
      if (latency_ns_ > std::numeric_limits<std::uint64_t>::max() - now_ns ||
          ((sequence & 1U) != 0U &&
           reorder_delay_ns_ > std::numeric_limits<std::uint64_t>::max() -
                                   now_ns - latency_ns_))
        return VirtualNetworkStatus::Capacity;
      const std::uint64_t due = now_ns + latency_ns_ +
          (((sequence & 1U) != 0U) ? reorder_delay_ns_ : 0U);
      const std::size_t copies = duplicate ? 2U : 1U;
      const std::size_t packet_count = recipients.size() * copies;
      if (packet_count > free_slot_count_)
        return VirtualNetworkStatus::Capacity;
      try {
        slots.reserve(packet_count);
        tokens.resize(packet_count);
      } catch (...) {
        return VirtualNetworkStatus::Capacity;
      }
      for (std::size_t n = 0U; n < packet_count; ++n)
        slots.push_back(free_slots_[--free_slot_count_]);
      const auto release_slots = [this, &slots]() noexcept {
        for (const std::size_t slot : slots)
          free_slots_[free_slot_count_++] = slot;
      };
      std::size_t scheduled = 0U;
      for (std::size_t n = 0U; n < packet_count; ++n) {
        const std::size_t recipient_index = n / copies;
        const std::size_t slot_index = slots[n];
        Packet &packet = packets_[slot_index];
        packet.frame = frame;
        packet.size = static_cast<std::size_t>(required);
        packet.source = source_address;
        packet.destination = recipients[recipient_index];
        const auto result = scheduler_.schedule(
            due, 0, event_key(slot_index, packet.generation + 1U), &tokens[n]);
        const VirtualNetworkStatus mapped = map_schedule(result);
        if (mapped != VirtualNetworkStatus::Ok) {
          for (std::size_t prior = 0U; prior < scheduled; ++prior)
            (void)scheduler_.cancel(tokens[prior]);
          release_slots();
          return mapped;
        }
        ++scheduled;
      }
      if (host->consume_message(&id) != UIM_OK) {
        for (std::size_t n = 0U; n < scheduled; ++n)
          (void)scheduler_.cancel(tokens[n]);
        release_slots();
        return VirtualNetworkStatus::Internal;
      }
      transmission_sequence_ = sequence;
      next_host_ = (host_index + 1U) % hosts.size();
      for (std::size_t n = 0U; n < packet_count; ++n) {
        Packet &packet = packets_[slots[n]];
        ++packet.generation;
        packet.token = tokens[n];
        packet.active = true;
      }
      if (frames_accepted_ != std::numeric_limits<std::uint64_t>::max())
        ++frames_accepted_;
      if (duplicate && duplicate_copies_ !=
                           std::numeric_limits<std::uint64_t>::max()) {
        const std::uint64_t amount = static_cast<std::uint64_t>(recipients.size());
        duplicate_copies_ = amount >
                std::numeric_limits<std::uint64_t>::max() - duplicate_copies_
            ? std::numeric_limits<std::uint64_t>::max()
            : duplicate_copies_ + amount;
      }
    }
    if (!progressed) break;
  }
  return VirtualNetworkStatus::Ok;
}

VirtualNetworkStatus VirtualNetwork::dispatch(std::uint64_t key,
                                               const uim_time_point_v1_t &now) noexcept {
  if ((key & kNetworkKeyBit) == 0U)
    return VirtualNetworkStatus::InvalidArgument;
  const std::size_t index = static_cast<std::size_t>((key >> 32U) & kNetworkSlotMask);
  const std::uint32_t generation = static_cast<std::uint32_t>(key);
  if (index >= packets_.size())
    return VirtualNetworkStatus::InvalidArgument;
  Packet &packet = packets_[index];
  if (!packet.active || packet.generation != generation)
    return VirtualNetworkStatus::InvalidArgument;
  if (packet.generation != std::numeric_limits<std::uint32_t>::max() &&
      free_slot_count_ >= free_slots_.size())
    return VirtualNetworkStatus::Internal;
  SimulationRuntimeHost *destination = find_endpoint(packet.destination);
  if (destination == nullptr || !link_connected(packet.source, packet.destination) ||
      destination->deliver_message_at(
          packet.frame.data(), packet.size, &now) != UIM_OK) {
    if (frames_dropped_ != std::numeric_limits<std::uint64_t>::max())
      ++frames_dropped_;
  } else if (frames_delivered_ != std::numeric_limits<std::uint64_t>::max()) {
    ++frames_delivered_;
  }
  packet.active = false;
  packet.size = 0U;
  packet.token = {};
  if (packet.generation != std::numeric_limits<std::uint32_t>::max())
    free_slots_[free_slot_count_++] = index;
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

bool VirtualNetwork::host_online(
    const SimulationRuntimeHost *host) const noexcept {
  for (const Endpoint &endpoint : endpoints_)
    if (endpoint.host == host) return endpoint.online;
  return false;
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
         endpoints_[source_index].online && endpoints_[destination_index].online &&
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
