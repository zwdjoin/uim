#include "runtime_session.hpp"

#include <cassert>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>

namespace {
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStats;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::RuntimeTopologyKind;
using uim::platforms::simulation::SimulationRuntimeSession;
using uim::platforms::simulation::TemperatureSample;

void test_single_device_session_and_drain() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 1U;
  config.period_ns = 10U;
  config.sample_capacity_per_device = 4U;
  config.max_events_per_run = 16U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.stop_drain_window_ns() == 1U);
  assert(session.run_until(30U) == RuntimeSessionStatus::Ok);

  RuntimeSessionStats stats = session.stats();
  assert(stats.configured_devices == 1U);
  assert(stats.cores_created == 1U && stats.cores_started == 1U);
  assert(stats.events_dispatched == 3U);
  assert(stats.provider_requests == 3U);
  assert(stats.provider_responses == 3U);
  assert(stats.completions_consumed == 3U);
  assert(stats.samples_produced == 3U);
  assert(stats.sum_core_allocator_peak_bytes > 0U);

  TemperatureSample sample{};
  for (std::uint64_t sequence = 1U; sequence <= 3U; ++sequence) {
    assert(session.take_sample(0U, &sample));
    assert(sample.operation_sequence == sequence);
    assert(sample.virtual_time_ns == sequence * 10U);
    assert(sample.milli_celsius ==
           20000 + static_cast<std::int32_t>((sequence - 1U) * 250U));
  }
  assert(!session.take_sample(0U, &sample));
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  stats = session.stats();
  assert(stats.cores_closed == 1U);
  assert(stats.core_allocator_current_bytes == 0U);
  assert(stats.sum_core_allocator_peak_bytes > 0U);
  assert(session.now_ns() == 30U);
}

void test_stop_drain_window_respects_run_event_budget() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 4U;
  config.period_ns = 100U;
  config.max_events_per_run = 100000U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.stop_drain_window_ns() == 625000U);
  assert(session.close() == RuntimeSessionStatus::Ok);

  RuntimeSessionConfig constrained{};
  constrained.device_count = 4U;
  constrained.period_ns = 1U;
  constrained.max_events_per_run = 1U;
  assert(session.open(constrained) == RuntimeSessionStatus::Ok);
  assert(session.stop_drain_window_ns() == 1U);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_stop_drain_window_has_nonzero_fallback_without_identity() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.period_ns = 25U;
  config.identity_enabled = false;
  config.identity_hello_interval_ns = 0U;
  config.route_pending_timeout_ns = 0U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.stop_drain_window_ns() == 25U);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_large_network_stop_drain_window_respects_event_budget() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 100U;
  config.period_ns = UINT64_C(1000000000000);
  config.max_events_per_run = 100000U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.identity_hello_interval_ns = UINT64_C(1000000);
  config.identity_neighbor_lease_ns = UINT64_C(5000000);
  config.route_pending_timeout_ns = UINT64_C(1000000000);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  RuntimeSessionStatus stop_status = session.request_stop();
  assert(stop_status == RuntimeSessionStatus::Ok ||
         stop_status == RuntimeSessionStatus::Busy);
  assert(session.stop_drain_window_ns() == UINT64_C(250000000));
  for (std::uint32_t attempt = 0U;
       stop_status == RuntimeSessionStatus::Busy && attempt < 8U; ++attempt) {
    const std::uint64_t end_ns =
        session.now_ns() + session.stop_drain_window_ns();
    assert(session.run_until(end_ns) == RuntimeSessionStatus::Ok);
    stop_status = session.request_stop();
  }
  assert(stop_status == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_small_network_stop_drain_reaches_route_deadline() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 10U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 30U;
  config.route_pending_timeout_ns = UINT64_C(1000000000);
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  const RuntimeSessionStatus stop_status = session.request_stop();
  assert(stop_status == RuntimeSessionStatus::Ok ||
         stop_status == RuntimeSessionStatus::Busy);
  assert(session.stop_drain_window_ns() == UINT64_C(1000000000));
  if (stop_status == RuntimeSessionStatus::Busy) {
    assert(session.run_until(UINT64_C(1000000000)) ==
           RuntimeSessionStatus::Ok);
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
  }
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_two_device_isolation_and_shared_time() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 5U;
  config.initial_milli_celsius = 17500;
  config.step_milli_celsius = 100;
  config.sample_capacity_per_device = 2U;
  config.max_events_per_run = 8U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(10U) == RuntimeSessionStatus::Ok);
  assert(session.now_ns() == 10U);
  const RuntimeSessionStats stats = session.stats();
  assert(stats.cores_created == 2U && stats.cores_started == 2U);
  assert(stats.events_dispatched == 4U);
  assert(stats.provider_requests == 4U && stats.provider_responses == 4U);
  assert(stats.completions_consumed == 4U && stats.samples_produced == 4U);

  TemperatureSample a{};
  TemperatureSample b{};
  assert(session.take_sample(0U, &a) && session.take_sample(1U, &b));
  assert(a.operation_sequence == 1U && b.operation_sequence == 1U);
  assert(a.virtual_time_ns == 5U && b.virtual_time_ns == 5U);
  assert(a.milli_celsius == 17500 && b.milli_celsius == 17500);
  assert(session.take_sample(0U, &a) && session.take_sample(1U, &b));
  assert(a.operation_sequence == 2U && b.operation_sequence == 2U);
  assert(a.virtual_time_ns == 10U && b.virtual_time_ns == 10U);
  assert(a.milli_celsius == 17600 && b.milli_celsius == 17600);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 2U);
}

void test_rejects_invalid_and_regressing_time() {
  SimulationRuntimeSession invalid;
  RuntimeSessionConfig config{};
  config.device_count = 101U;
  assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);

  config = RuntimeSessionConfig{};
  config.initial_time_ns = std::numeric_limits<std::uint64_t>::max() - 2U;
  config.period_ns = 3U;
  assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);

  SimulationRuntimeSession session;
  config = RuntimeSessionConfig{};
  config.period_ns = 10U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(5U) == RuntimeSessionStatus::Ok);
  assert(session.run_until(4U) == RuntimeSessionStatus::ClockRegression);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_full_sample_ring_recovers_on_next_run() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 1U;
  config.period_ns = 10U;
  config.sample_capacity_per_device = 1U;
  config.max_events_per_run = 8U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);

  assert(session.run_until(20U) == RuntimeSessionStatus::Capacity);
  assert(session.now_ns() == 20U);
  TemperatureSample sample{};
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 1U);

  /* run_until services the retained Core completion before advancing DES. */
  assert(session.run_until(30U) == RuntimeSessionStatus::Capacity);
  assert(session.now_ns() == 30U);
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 2U);
  assert(session.run_until(30U) == RuntimeSessionStatus::Ok);
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 3U);
  const RuntimeSessionStats stats = session.stats();
  assert(stats.provider_requests == 3U && stats.provider_responses == 3U);
  assert(stats.completions_consumed == 3U && stats.samples_produced == 3U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 1U);
}

void test_close_requires_samples_to_be_drained() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.period_ns = 10U;
  config.sample_capacity_per_device = 2U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(10U) == RuntimeSessionStatus::Ok);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Busy);
  TemperatureSample sample{};
  assert(session.take_sample(0U, &sample));
  assert(sample.operation_sequence == 1U);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 1U);
}

void test_two_core_virtual_message_delivery_and_safe_close() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.period_ns = 100U;
  config.network_enabled = true;
  config.network_latency_ns = 4U;
  config.network_session_generation = 77U;
  config.network_packet_capacity = 2U;
  config.message_queue_capacity_per_core = 1U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  constexpr char text[] = "packet";
  assert(session.send_message(0U, 1U, 7U, text, sizeof(text) - 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.send_message(0U, 1U, 7U, text, sizeof(text) - 1U) ==
         RuntimeSessionStatus::Capacity);
  assert(session.run_until(3U) == RuntimeSessionStatus::Ok);
  assert(session.stats().network.frames_accepted == 1U);
  assert(session.stats().network.frames_delivered == 0U);
  assert(session.request_stop() == RuntimeSessionStatus::Busy);
  assert(session.run_until(4U) == RuntimeSessionStatus::Ok);
  assert(session.stats().network.frames_delivered == 1U);
  std::array<unsigned char, 16U> payload{};
  uim_core_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_message(1U, &view, payload.data(), payload.size(),
                                 &required) == UIM_OK);
  assert(required == sizeof(text) - 1U);
  assert(std::memcmp(payload.data(), text, sizeof(text) - 1U) == 0);
  assert(view.source_address == UINT64_C(0x100000000) &&
         view.destination_address == UINT64_C(0x100000001));
  assert(view.session_generation == 77U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}

void test_virtual_network_drop_duplicate_reorder_and_disconnect() {
  using uim::platforms::simulation::VirtualNetworkMetrics;
  std::array<unsigned char, 16U> received{};
  uim_core_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  std::uint64_t required = 0U;
  constexpr char data[] = "x";

  {
    SimulationRuntimeSession session;
    RuntimeSessionConfig config{};
    config.device_count = 2U;
    config.period_ns = 100U;
    config.network_enabled = true;
    config.network_drop_every_n = 1U;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    assert(session.send_message(0U, 1U, 9U, data, 1U) == RuntimeSessionStatus::Ok);
    assert(session.run_until(1U) == RuntimeSessionStatus::Ok);
    const VirtualNetworkMetrics metrics = session.stats().network;
    assert(metrics.frames_accepted == 1U && metrics.frames_dropped == 1U);
    assert(metrics.frames_pending_peak == 0U);
    assert(metrics.frame_bytes_pending_peak == 0U &&
           metrics.maximum_frame_size_bytes > 0U);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_CORE_RUNTIME_ERR_EMPTY);
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
    assert(session.stats().network.frames_accepted == 1U);
    assert(session.stats().network.frames_delivered == 0U);
    assert(session.stats().network.frames_dropped == 1U);
  }
  {
    SimulationRuntimeSession session;
    RuntimeSessionConfig config{};
    config.device_count = 2U;
    config.period_ns = 100U;
    config.network_enabled = true;
    config.network_duplicate_every_n = 1U;
    config.message_queue_capacity_per_core = 4U;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    assert(session.send_message(0U, 1U, 9U, data, 1U) == RuntimeSessionStatus::Ok);
    assert(session.run_until(1U) == RuntimeSessionStatus::Ok);
    const VirtualNetworkMetrics metrics = session.stats().network;
    assert(metrics.duplicate_copies == 1U && metrics.frames_delivered == 2U);
    assert(metrics.frames_pending_peak == 2U);
    assert(metrics.frame_bytes_pending == 0U &&
           metrics.frame_bytes_pending_peak ==
               2U * metrics.maximum_frame_size_bytes);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    const std::uint64_t first_sequence = view.sequence;
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    assert(view.sequence == first_sequence);
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
    assert(session.stats().network.frames_delivered == 2U);
    assert(session.stats().network.frames_dropped == 0U);
  }
  {
    SimulationRuntimeSession session;
    RuntimeSessionConfig config{};
    config.device_count = 2U;
    config.period_ns = 100U;
    config.network_enabled = true;
    config.network_latency_ns = 1U;
    config.network_reorder_delay_ns = 4U;
    config.message_queue_capacity_per_core = 4U;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    assert(session.send_message(0U, 1U, 9U, "a", 1U) == RuntimeSessionStatus::Ok);
    assert(session.send_message(0U, 1U, 9U, "b", 1U) == RuntimeSessionStatus::Ok);
    assert(session.run_until(1U) == RuntimeSessionStatus::Ok);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    assert(received[0] == static_cast<unsigned char>('b'));
    assert(session.run_until(5U) == RuntimeSessionStatus::Ok);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    assert(received[0] == static_cast<unsigned char>('a'));
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
  }
  {
    SimulationRuntimeSession session;
    RuntimeSessionConfig config{};
    config.device_count = 2U;
    config.period_ns = 100U;
    config.network_enabled = true;
    config.network_latency_ns = 2U;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    assert(session.send_message(0U, 1U, 9U, data, 1U) == RuntimeSessionStatus::Ok);
    assert(session.run_until(0U) == RuntimeSessionStatus::Ok);
    assert(session.set_link(0U, 1U, false));
    assert(session.set_link(0U, 1U, true));
    assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
    assert(session.stats().network.frames_dropped == 1U);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) != UIM_OK);
    assert(session.send_message(0U, 1U, 9U, data, 1U) == RuntimeSessionStatus::Ok);
    assert(session.run_until(4U) == RuntimeSessionStatus::Ok);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
  }
  {
    SimulationRuntimeSession session;
    RuntimeSessionConfig config{};
    config.device_count = 2U;
    config.period_ns = 100U;
    config.network_enabled = true;
    config.network_packet_capacity = 1U;
    config.network_latency_ns = 1U;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    assert(session.send_message(0U, 1U, 9U, "a", 1U) == RuntimeSessionStatus::Ok);
    assert(session.send_message(1U, 0U, 9U, "b", 1U) == RuntimeSessionStatus::Ok);
    assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
    assert(session.receive_message(1U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    assert(received[0] == static_cast<unsigned char>('a'));
    assert(session.receive_message(0U, &view, received.data(), received.size(),
                                   &required) == UIM_OK);
    assert(received[0] == static_cast<unsigned char>('b'));
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
  }
  {
    SimulationRuntimeSession invalid;
    RuntimeSessionConfig config{};
    config.device_count = 2U;
    config.network_enabled = true;
    config.network_packet_capacity = 1U;
    config.network_duplicate_every_n = 1U;
    assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);
  }
}

void test_configurable_virtual_topologies_and_resource_metrics() {
  using Link = std::pair<std::size_t, std::size_t>;
  const auto verify = [](RuntimeTopologyKind topology, std::size_t devices,
                        std::size_t grid_columns,
                        const std::vector<Link> &links,
                        const std::vector<std::size_t> &expected) {
    SimulationRuntimeSession session;
    RuntimeSessionConfig config{};
    config.device_count = devices;
    config.period_ns = 100U;
    config.network_enabled = true;
    config.identity_enabled = true;
    config.network_packet_capacity = 256U;
    config.topology = topology;
    config.grid_columns = grid_columns;
    config.topology_links = links;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    for (std::size_t i = 0U; i < devices; ++i) {
      std::size_t direct_peers = 0U;
      assert(session.network_direct_peer_count(i, &direct_peers));
      assert(direct_peers == expected[i]);
    }
    assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
    for (std::size_t i = 0U; i < devices; ++i) {
      std::uint64_t discovered = 0U;
      assert(session.identity_neighbor_count(i, &discovered) == UIM_OK);
      assert(discovered == expected[i]);
    }
    const auto memory = session.resource_metrics();
    const auto stats = session.stats();
    assert(stats.network.frames_pending_peak > 0U);
    assert(stats.network.frames_pending_peak <= config.network_packet_capacity);
    assert(stats.network.frame_bytes_pending == 0U);
    assert(stats.network.frame_bytes_pending_peak <=
           stats.network.frames_pending_peak *
               UIM_CORE_MESSAGE_MAX_FRAME_V1);
    assert(stats.network.maximum_frame_size_bytes <=
           UIM_CORE_MESSAGE_MAX_FRAME_V1);
    assert(memory.core_allocator_current_bytes ==
           stats.core_allocator_current_bytes);
    assert(memory.core_allocator_peak_sum_bytes ==
           stats.sum_core_allocator_peak_bytes);
    assert(memory.host_owned_storage_bytes > 0U);
    assert(memory.des_owned_storage_bytes > 0U);
    assert(memory.hal_owned_storage_bytes > 0U);
    assert(memory.virtual_network_owned_storage_bytes > 0U);
    assert(memory.other_owned_storage_bytes > 0U);
    assert(memory.accounted_owned_storage_bytes >=
           memory.core_allocator_peak_sum_bytes);
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
    assert(session.stats().network.frames_pending == 0U);
  };

  verify(RuntimeTopologyKind::FullMesh, 4U, 0U, {}, {3U, 3U, 3U, 3U});
  verify(RuntimeTopologyKind::Chain, 5U, 0U, {}, {1U, 2U, 2U, 2U, 1U});
  verify(RuntimeTopologyKind::Ring, 5U, 0U, {}, {2U, 2U, 2U, 2U, 2U});
  verify(RuntimeTopologyKind::Grid, 6U, 3U, {}, {2U, 3U, 2U, 2U, 3U, 2U});
  verify(RuntimeTopologyKind::Grid, 6U, 0U, {},
         {2U, 3U, 2U, 2U, 3U, 2U});
  verify(RuntimeTopologyKind::Star, 5U, 0U, {}, {4U, 1U, 1U, 1U, 1U});
  verify(RuntimeTopologyKind::Explicit, 5U, 0U,
         {{0U, 1U}, {1U, 2U}, {3U, 4U}}, {1U, 2U, 1U, 1U, 1U});

  for (const std::vector<Link> &invalid_links :
       {std::vector<Link>{{0U, 0U}}, std::vector<Link>{{0U, 1U}, {1U, 0U}},
        std::vector<Link>{{0U, 5U}}}) {
    SimulationRuntimeSession invalid;
    RuntimeSessionConfig config{};
    config.device_count = 5U;
    config.network_enabled = true;
    config.topology = RuntimeTopologyKind::Explicit;
    config.topology_links = invalid_links;
    assert(invalid.open(config) == RuntimeSessionStatus::InvalidArgument);
  }
}

void test_coordinated_sleep_wake_and_virtual_energy() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.topology = RuntimeTopologyKind::Chain;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.routing_enabled = true;
  config.period_ns = 10U;
  config.identity_hello_interval_ns = 100U;
  config.identity_neighbor_lease_ns = 300U;
  config.network_latency_ns = 1U;
  config.network_packet_capacity = 32U;
  config.sample_capacity_per_device = 256U;
  config.virtual_energy.tx_uj_per_frame = 3U;
  config.virtual_energy.rx_uj_per_delivered_frame = 5U;
  config.virtual_energy.compute_uj_per_host_service = 7U;
  config.virtual_energy.idle_power_uw = 5000000U;
  config.virtual_energy.sleep_power_uw = 1000000U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(20U) == RuntimeSessionStatus::Ok);

  /* The middle node is an articulation relay: both neighbors would be left
     with no other authenticated peer, so they must veto its sleep request. */
  assert(session.request_device_sleep(1U, 1000U) ==
         RuntimeSessionStatus::Busy);
  RuntimeSessionStats stats = session.stats();
  assert(stats.sleep.requests == 1U && stats.sleep.vetoes == 1U &&
         stats.sleep.commits == 0U);

  /* A leaf can sleep because its neighbor has an alternate authenticated
     neighbor. Core timers continue while only the network interface sleeps. */
  assert(session.request_device_sleep(0U, 1000U) == RuntimeSessionStatus::Ok);
  bool sleeping = false;
  assert(session.device_sleeping(0U, &sleeping) && sleeping);
  assert(session.set_device_network_online(0U, true) == false);
  assert(session.run_until(1010U) == RuntimeSessionStatus::Ok);
  assert(session.device_sleeping(0U, &sleeping) && sleeping);
  TemperatureSample sample{};
  assert(session.take_sample(0U, &sample));
  assert(sample.virtual_time_ns == 10U);

  assert(session.run_until(1020U) == RuntimeSessionStatus::Ok);
  assert(session.device_sleeping(0U, &sleeping) && !sleeping);
  bool online = false;
  assert(session.device_network_online(0U, &online) && online);
  stats = session.stats();
  assert(stats.sleep.approvals == 1U && stats.sleep.commits == 1U &&
         stats.sleep.wakeups == 1U && stats.sleep.devices_sleeping == 0U);
  assert(stats.virtual_energy.tx_uj > 0U && stats.virtual_energy.rx_uj > 0U &&
         stats.virtual_energy.compute_uj > 0U &&
         stats.virtual_energy.idle_uj > 0U &&
         stats.virtual_energy.sleep_uj > 0U);
  uim::platforms::simulation::RuntimeVirtualEnergyMetrics leaf_energy{};
  assert(session.device_virtual_energy(0U, &leaf_energy));
  assert(leaf_energy.sleep_uj == 1U);
  assert(stats.virtual_energy.tx_uj ==
         stats.network.frames_accepted * config.virtual_energy.tx_uj_per_frame);
  assert(stats.virtual_energy.rx_uj ==
         stats.network.frames_delivered *
             config.virtual_energy.rx_uj_per_delivered_frame);
  assert(session.run_until(1025U) == RuntimeSessionStatus::Ok);

  constexpr char message[] = "awake-again";
  assert(session.send_message(1U, 0U, 99U, message,
                              sizeof(message) - 1U) ==
         RuntimeSessionStatus::Ok);
  assert(session.run_until(1200U) == RuntimeSessionStatus::Ok);
  std::array<unsigned char, 32U> payload{};
  uim_core_authenticated_message_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
  std::uint64_t required = 0U;
  assert(session.receive_authenticated_message(0U, &view, payload.data(),
      payload.size(), &required) == UIM_OK);
  assert(view.message_type == 99U && required == sizeof(message) - 1U &&
         std::memcmp(payload.data(), message, required) == 0);

  assert(session.run_until(2510U) == RuntimeSessionStatus::Ok);
  for (std::size_t device = 0U; device < 3U; ++device)
    while (session.take_sample(device, &sample)) {}
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  stats = session.stats();
  assert(stats.cores_closed == 3U && stats.sleep.wakeups == 1U &&
         stats.virtual_energy.sleep_uj > 0U);
}

void test_close_cancels_pending_sleep_wake() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 3U;
  config.topology = RuntimeTopologyKind::Chain;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.period_ns = 1000U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 30U;
  config.network_latency_ns = 1U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
  assert(session.request_device_sleep(0U, 100U) == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  assert(session.stats().cores_closed == 3U);
  assert(session.run_until(200U) == RuntimeSessionStatus::InvalidState);
}

void test_sleep_veto_preserves_last_authenticated_neighbor() {
  SimulationRuntimeSession session;
  RuntimeSessionConfig config{};
  config.device_count = 2U;
  config.topology = RuntimeTopologyKind::Chain;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.period_ns = 1000U;
  config.identity_hello_interval_ns = 10U;
  config.identity_neighbor_lease_ns = 30U;
  config.network_latency_ns = 1U;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
  assert(session.request_device_sleep(0U, 100U) == RuntimeSessionStatus::Busy);
  assert(session.stats().sleep.vetoes == 1U);
  assert(session.request_stop() == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
}
} // namespace

int main() {
  test_single_device_session_and_drain();
  test_stop_drain_window_respects_run_event_budget();
  test_stop_drain_window_has_nonzero_fallback_without_identity();
  test_large_network_stop_drain_window_respects_event_budget();
  test_small_network_stop_drain_reaches_route_deadline();
  test_two_device_isolation_and_shared_time();
  test_rejects_invalid_and_regressing_time();
  test_full_sample_ring_recovers_on_next_run();
  test_close_requires_samples_to_be_drained();
  test_two_core_virtual_message_delivery_and_safe_close();
  test_virtual_network_drop_duplicate_reorder_and_disconnect();
  test_configurable_virtual_topologies_and_resource_metrics();
  test_coordinated_sleep_wake_and_virtual_energy();
  test_close_cancels_pending_sleep_wake();
  test_sleep_veto_preserves_last_authenticated_neighbor();
}
