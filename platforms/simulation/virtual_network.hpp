#ifndef UIM_SIMULATION_VIRTUAL_NETWORK_HPP
#define UIM_SIMULATION_VIRTUAL_NETWORK_HPP

#include "runtime_host.hpp"
#include "event_scheduler.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace uim::platforms::simulation {

enum class VirtualNetworkStatus { Ok, Busy, NoRoute, Capacity, InvalidArgument, Internal };

struct VirtualNetworkMetrics {
  /* Accepted counts Core outbox frames consumed by the medium; it is not a
   * delivery-success count and can overlap with the dropped outcome below. */
  std::uint64_t frames_accepted = 0;
  std::uint64_t frames_delivered = 0;
  std::uint64_t frames_dropped = 0;
  std::uint64_t duplicate_copies = 0;
  std::uint64_t transmissions = 0;
  std::size_t frames_pending = 0;
  std::size_t frames_pending_peak = 0;
  std::uint64_t frame_bytes_pending = 0;
  std::uint64_t frame_bytes_pending_peak = 0;
  /* Largest valid Core outbox frame observed, including an attempt that is
   * later backpressured or dropped before packet scheduling. */
  std::size_t maximum_frame_size_bytes = 0;
};

struct VirtualNetworkEndpointMetrics {
  std::uint64_t transmitted_frames = 0;
  std::uint64_t received_frames = 0;
};

/* Deterministic one-hop datagram medium. It sees opaque versioned frames only;
 * endpoint application state remains behind the public Core C ABI. */
class VirtualNetwork final {
public:
  VirtualNetwork(uim::sim::EventScheduler &, std::uint64_t latency_ns,
                 std::size_t packet_capacity, std::size_t endpoint_capacity,
                 std::uint64_t drop_every_n = 0,
                 std::uint64_t duplicate_every_n = 0,
                 std::uint64_t reorder_delay_ns = 0);
  VirtualNetwork(const VirtualNetwork &) = delete;
  VirtualNetwork &operator=(const VirtualNetwork &) = delete;

  [[nodiscard]] bool add_endpoint(std::uint64_t address,
                                  SimulationRuntimeHost *) noexcept;
  [[nodiscard]] bool set_link(std::uint64_t source, std::uint64_t destination,
                              bool connected) noexcept;
  /* Changes network membership only; the Core/Host stays alive. */
  [[nodiscard]] bool set_endpoint_online(std::uint64_t address,
                                         bool online) noexcept;
  [[nodiscard]] bool endpoint_online(std::uint64_t address) const noexcept;
  [[nodiscard]] bool endpoint_membership_generation_has_room(
      std::uint64_t address, std::uint64_t increments) const noexcept;
  /* Replaces the default full-mesh links with an empty bounded topology. */
  [[nodiscard]] bool clear_links() noexcept;
  [[nodiscard]] std::size_t direct_peer_count(std::uint64_t address) const noexcept;
  [[nodiscard]] bool direct_peer_at(std::uint64_t address, std::size_t index,
                                    std::uint64_t *out_peer) const noexcept;
  [[nodiscard]] bool endpoint_metrics(
      std::uint64_t address, VirtualNetworkEndpointMetrics *out) const noexcept;
  /* Object/vector storage plus packet frame bytes; excludes allocator overhead. */
  [[nodiscard]] std::uint64_t owned_storage_bytes() const noexcept;
  [[nodiscard]] VirtualNetworkStatus pump(
      const std::vector<SimulationRuntimeHost *> &, std::uint64_t now_ns) noexcept;
  [[nodiscard]] VirtualNetworkStatus dispatch(std::uint64_t event_key,
      const uim_time_point_v1_t &now) noexcept;
  [[nodiscard]] VirtualNetworkMetrics metrics() const noexcept;
  [[nodiscard]] bool empty() const noexcept;

private:
  struct Endpoint {
    std::uint64_t address = 0;
    SimulationRuntimeHost *host = nullptr;
    bool online = true;
    std::uint64_t membership_generation = 1U;
    std::uint64_t transmitted_frames = 0U;
    std::uint64_t received_frames = 0U;
  };
  struct Packet {
    std::unique_ptr<unsigned char[]> frame;
    std::size_t size = 0;
    std::size_t frame_capacity = 0;
    std::uint32_t generation = 0;
    std::uint64_t source = 0;
    std::uint64_t destination = 0;
    std::uint64_t source_membership_generation = 0;
    std::uint64_t destination_membership_generation = 0;
    std::uint64_t link_generation = 0;
    uim::sim::EventToken token{};
    bool active = false;
  };
  struct Link {
    std::uint64_t generation = 1U;
    bool connected = false;
  };
  [[nodiscard]] SimulationRuntimeHost *find_endpoint(std::uint64_t) const noexcept;
  [[nodiscard]] Endpoint *find_endpoint_record(std::uint64_t) noexcept;
  [[nodiscard]] const Endpoint *find_endpoint_record(
      std::uint64_t) const noexcept;
  [[nodiscard]] bool link_state(std::uint64_t source,
                               std::uint64_t destination,
                               bool *out_connected,
                               std::uint64_t *out_generation) const noexcept;
  [[nodiscard]] bool host_online(const SimulationRuntimeHost *) const noexcept;
  [[nodiscard]] bool link_connected(std::uint64_t, std::uint64_t) const noexcept;
  [[nodiscard]] static std::uint64_t event_key(std::size_t,
                                                std::uint32_t) noexcept;
  [[nodiscard]] VirtualNetworkStatus map_schedule(uim::sim::SchedulerStatus) const noexcept;

  uim::sim::EventScheduler &scheduler_;
  std::uint64_t latency_ns_;
  std::uint64_t drop_every_n_;
  std::uint64_t duplicate_every_n_;
  std::uint64_t reorder_delay_ns_;
  std::uint64_t transmission_sequence_ = 0;
  std::size_t endpoint_capacity_;
  std::size_t next_host_ = 0;
  std::vector<Endpoint> endpoints_;
  std::vector<Link> links_;
  std::vector<Packet> packets_;
  std::vector<std::size_t> free_slots_;
  std::size_t free_slot_count_ = 0;
  std::size_t peak_frames_pending_ = 0;
  std::uint64_t frame_bytes_pending_ = 0;
  std::uint64_t peak_frame_bytes_pending_ = 0;
  std::size_t maximum_frame_size_bytes_ = 0;
  std::uint64_t frames_accepted_ = 0;
  std::uint64_t frames_delivered_ = 0;
  std::uint64_t frames_dropped_ = 0;
  std::uint64_t duplicate_copies_ = 0;
};

} // namespace uim::platforms::simulation

#endif
