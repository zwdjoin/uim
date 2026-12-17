#include "runtime_session.hpp"

#include "event_scheduler.hpp"
#include "indexed_event_heap.hpp"

#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <set>
#include <utility>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace {
using uim::platforms::simulation::RuntimeHostMetrics;
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeSessionStats;
using uim::platforms::simulation::RuntimeSessionStatus;
using uim::platforms::simulation::SimulationRuntimeSession;
using uim::platforms::simulation::TemperatureSample;

constexpr std::uint64_t kInitialNs = 0U;
constexpr std::uint64_t kPeriodNs = 10000U;
constexpr std::uint64_t kDurationNs = 100000U;
constexpr std::uint64_t kSamplesPerDevice = kDurationNs / kPeriodNs;
constexpr std::size_t kSampleCapacity = 16U;
constexpr std::uint64_t kCoreBudgetBytes = UINT64_C(1) << 16U;
constexpr std::uint64_t kFnvOffset = UINT64_C(14695981039346656037);
constexpr std::uint64_t kFnvPrime = UINT64_C(1099511628211);

struct RunSummary {
  std::uint64_t digest = kFnvOffset;
  std::uint64_t samples = 0U;
  std::uint64_t events = 0U;
};

void hash_u64(std::uint64_t value, std::uint64_t *hash) {
  for (unsigned int shift = 0U; shift < 64U; shift += 8U) {
    *hash ^= (value >> shift) & UINT64_C(0xff);
    *hash *= kFnvPrime;
  }
}

std::size_t align_up(std::size_t value, std::size_t alignment) {
  assert(alignment != 0U);
  const std::size_t remainder = value % alignment;
  return remainder == 0U ? value : value + (alignment - remainder);
}

std::uint64_t current_rss_bytes() {
#if defined(__linux__)
  std::ifstream statm("/proc/self/statm");
  std::uint64_t total_pages = 0U;
  std::uint64_t resident_pages = 0U;
  long page_size = 0;
  if (!(statm >> total_pages >> resident_pages))
    return 0U;
  page_size = sysconf(_SC_PAGESIZE);
  if (page_size <= 0 ||
      resident_pages > std::numeric_limits<std::uint64_t>::max() /
                           static_cast<std::uint64_t>(page_size))
    return 0U;
  return resident_pages * static_cast<std::uint64_t>(page_size);
#else
  return 0U;
#endif
}

RunSummary run_once(std::size_t device_count, std::size_t repetition) {
  RuntimeSessionConfig config{};
  config.device_count = device_count;
  config.initial_time_ns = kInitialNs;
  config.time_domain_id = 41U;
  config.epoch_id = 7U;
  config.period_ns = kPeriodNs;
  config.initial_milli_celsius = 19000;
  config.step_milli_celsius = 125;
  config.sample_capacity_per_device = kSampleCapacity;
  config.max_events_per_run = 100000U;
  config.allocator_budget_bytes = kCoreBudgetBytes;

  const auto wall_start = std::chrono::steady_clock::now();
  SimulationRuntimeSession session;
  assert(session.open(config) == RuntimeSessionStatus::Ok);
  RuntimeSessionStats stats = session.stats();
  assert(stats.configured_devices == device_count);
  assert(stats.cores_created == device_count);
  assert(stats.cores_started == device_count);
  assert(session.run_until(kInitialNs + kDurationNs) ==
         RuntimeSessionStatus::Ok);
  stats = session.stats();

  RunSummary summary{};
  summary.events = stats.events_dispatched;
  std::set<std::pair<std::size_t, std::uint64_t>> unique_keys;
  std::uint64_t allocator_current_sum = 0U;
  std::uint64_t allocator_peak_sum = 0U;
  for (std::size_t device = 0U; device < device_count; ++device) {
    RuntimeHostMetrics metrics{};
    assert(session.device_metrics(device, &metrics));
    allocator_current_sum += metrics.core_allocator_current_bytes;
    allocator_peak_sum += metrics.core_allocator_peak_bytes;
    assert(metrics.provider_requests == kSamplesPerDevice);
    assert(metrics.provider_responses == kSamplesPerDevice);
    assert(metrics.completions_consumed == kSamplesPerDevice);
    assert(metrics.samples_produced == kSamplesPerDevice);

    std::uint64_t device_samples = 0U;
    TemperatureSample sample{};
    while (session.take_sample(device, &sample)) {
      ++device_samples;
      assert(sample.operation_sequence == device_samples);
      assert(sample.virtual_time_ns == device_samples * kPeriodNs);
      assert(sample.milli_celsius ==
             19000 + static_cast<std::int32_t>((device_samples - 1U) * 125U));
      assert(unique_keys.emplace(device, sample.operation_sequence).second);
      hash_u64(static_cast<std::uint64_t>(device), &summary.digest);
      hash_u64(sample.operation_sequence, &summary.digest);
      hash_u64(sample.virtual_time_ns, &summary.digest);
      hash_u64(static_cast<std::uint32_t>(sample.milli_celsius),
               &summary.digest);
    }
    assert(device_samples == kSamplesPerDevice);
    summary.samples += device_samples;
    std::cout << "{\"type\":\"core\",\"devices\":" << device_count
              << ",\"repetition\":" << repetition << ",\"device\":"
              << device << ",\"allocator_current_bytes\":"
              << metrics.core_allocator_current_bytes
              << ",\"allocator_peak_bytes\":"
              << metrics.core_allocator_peak_bytes << "}\n";
  }

  assert(summary.samples == device_count * kSamplesPerDevice);
  assert(unique_keys.size() == summary.samples);
  assert(stats.provider_requests == summary.samples);
  assert(stats.provider_responses == summary.samples);
  assert(stats.completions_consumed == summary.samples);
  assert(stats.samples_produced == summary.samples);

  const RuntimeSessionStatus stopped = session.request_stop();
  assert(stopped == RuntimeSessionStatus::Ok);
  assert(session.close() == RuntimeSessionStatus::Ok);
  const RuntimeSessionStats closed = session.stats();
  assert(closed.cores_closed == device_count);
  assert(closed.core_allocator_current_bytes == 0U);
  const auto wall_end = std::chrono::steady_clock::now();
  const std::uint64_t wall_ns = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(wall_end - wall_start)
          .count());
  const double wall_seconds = static_cast<double>(wall_ns) / 1.0e9;

  const std::size_t estimated_heap_slot_bytes = align_up(
      sizeof(uim::sim::EventOrderKey) + 2U * sizeof(std::uint64_t) +
          sizeof(std::size_t) + 2U * sizeof(bool),
      alignof(std::size_t));
  const std::uint64_t estimated_des_heap_bytes =
      static_cast<std::uint64_t>(device_count) *
      static_cast<std::uint64_t>(estimated_heap_slot_bytes +
                                 2U * sizeof(std::size_t));
  const std::size_t estimated_hal_slot_bytes = align_up(
      sizeof(std::uint64_t) + sizeof(uim::sim::EventToken) +
          2U * sizeof(std::uint32_t),
      alignof(std::size_t));
  const std::uint64_t estimated_hal_bytes =
      static_cast<std::uint64_t>(device_count) *
      static_cast<std::uint64_t>(estimated_hal_slot_bytes);
  const std::uint64_t host_buffer_payload_bytes =
      static_cast<std::uint64_t>(device_count) *
      (UINT64_C(1) + UINT64_C(4) +
       static_cast<std::uint64_t>(kSampleCapacity) *
           sizeof(TemperatureSample));
  const std::uint64_t tracked_peak_estimate =
      allocator_peak_sum + host_buffer_payload_bytes +
      estimated_des_heap_bytes + estimated_hal_bytes;

  std::cout << "{\"type\":\"scale_run\",\"devices\":" << device_count
            << ",\"repetition\":" << repetition
            << ",\"cores_created\":" << closed.cores_created
            << ",\"cores_started\":" << closed.cores_started
            << ",\"cores_closed\":" << closed.cores_closed
            << ",\"events_dispatched\":" << summary.events
            << ",\"provider_requests\":" << closed.provider_requests
            << ",\"provider_responses\":" << closed.provider_responses
            << ",\"provider_failures\":0,\"completions_consumed\":"
            << closed.completions_consumed << ",\"samples\":"
            << summary.samples << ",\"unique_keys\":" << unique_keys.size()
            << ",\"duplicate_or_lost_keys\":0"
            << ",\"core_allocator_current_bytes_before_close\":"
            << allocator_current_sum << ",\"core_allocator_peak_sum_bytes\":"
            << allocator_peak_sum << ",\"host_buffer_payload_bytes\":"
            << host_buffer_payload_bytes
            << ",\"des_heap_capacity\":" << device_count
            << ",\"des_heap_estimated_backing_bytes\":"
            << estimated_des_heap_bytes << ",\"hal_slot_capacity\":"
            << device_count << ",\"hal_slots_estimated_bytes\":"
            << estimated_hal_bytes << ",\"tracked_peak_estimate_bytes\":"
            << tracked_peak_estimate << ",\"tracked_memory_scope\":\"Core allocator peak sum plus requested Host buffer payload and derived DES/HAL backing estimates; excludes allocator metadata and other process allocations\""
            << ",\"rss_current_bytes\":";
  const std::uint64_t rss = current_rss_bytes();
  if (rss == 0U)
    std::cout << "null";
  else
    std::cout << rss;
  std::cout << ",\"rss_source\":\"/proc/self/statm resident pages; null if unavailable\""
            << ",\"wall_ns\":" << wall_ns << ",\"events_per_second\":"
            << std::fixed << std::setprecision(3)
            << (wall_seconds == 0.0 ? 0.0 : summary.events / wall_seconds)
            << ",\"samples_per_second\":"
            << (wall_seconds == 0.0 ? 0.0 : summary.samples / wall_seconds)
            << ",\"virtual_ns_per_wall_second\":"
            << (wall_seconds == 0.0 ? 0.0 : kDurationNs / wall_seconds)
            << ",\"summary_fnv1a64\":\"" << std::hex << std::setw(16)
            << std::setfill('0') << summary.digest << std::dec
            << "\",\"time_domain_id\":41,\"epoch_id\":7"
            << ",\"stop\":\"ok\",\"close\":\"ok\"}\n";
  return summary;
}

void test_real_core_scale_and_repeatability() {
  constexpr std::array<std::size_t, 4U> sizes = {1U, 2U, 10U, 100U};
  for (const std::size_t device_count : sizes) {
    const RunSummary first = run_once(device_count, 1U);
    const RunSummary second = run_once(device_count, 2U);
    assert(first.digest == second.digest);
    assert(first.samples == second.samples);
    assert(first.events == second.events);
  }
}

void test_real_core_remote_network_scale() {
  constexpr std::array<std::size_t, 4U> sizes = {1U, 2U, 10U, 100U};
  for (const std::size_t devices : sizes) {
    RuntimeSessionConfig config{};
    config.device_count = devices;
    config.topology = uim::platforms::simulation::RuntimeTopologyKind::Ring;
    config.time_domain_id = 51U;
    config.epoch_id = 9U;
    config.period_ns = 100000U;
    config.sample_capacity_per_device = 4U;
    config.network_enabled = true;
    config.identity_enabled = true;
    config.remote_capability_enabled = devices > 1U;
    config.identity_hello_interval_ns = 1000000U;
    config.identity_neighbor_lease_ns = 5000000U;
    config.remote_capability_timeout_ns = 300000U;
    config.message_queue_capacity_per_core = 128U;
    config.network_packet_capacity = devices * devices + devices;
    if (devices > 1U)
      config.remote_capability_grants.emplace_back(0U, 1U);

    const auto wall_start = std::chrono::steady_clock::now();
    SimulationRuntimeSession session;
    assert(session.open(config) == RuntimeSessionStatus::Ok);
    RuntimeSessionStats opened = session.stats();
    assert(opened.cores_created == devices && opened.cores_started == devices);
    assert(session.run_until(2U) == RuntimeSessionStatus::Ok);
    std::uint64_t neighbors = 0U;
    assert(session.identity_neighbor_count(0U, &neighbors) == UIM_OK);
    const std::uint64_t expected_neighbors = devices == 1U
        ? 0U : (devices == 2U ? 1U : 2U);
    assert(neighbors == expected_neighbors);

    std::uint64_t query_id = 0U;
    std::uint64_t invoke_id = 0U;
    std::uint32_t remote_value = 0U;
    if (devices > 1U) {
      assert(session.remote_capability_query(0U, 1U, 0U, &query_id) == UIM_OK);
      assert(session.run_until(5U) == RuntimeSessionStatus::Ok);
      uim_core_remote_capability_response_v1_t query{};
      assert(session.remote_capability_response_next(0U, &query) == UIM_OK);
      assert(query.request_id == query_id &&
             query.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
             query.capability_count == 1U);

      uim_remote_capability_reference_v1_t reference{};
      reference.struct_size = sizeof(reference);
      reference.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
      std::memcpy(reference.device_id, query.source_device_id,
                  sizeof(reference.device_id));
      reference.session_generation = query.source_session_generation;
      reference.remote_token = query.capabilities[0].remote_token;
      reference.capability_kind = query.capabilities[0].capability_kind;
      reference.operation_kind_count =
          query.capabilities[0].operation_kind_count;
      std::memcpy(reference.operation_kinds, query.capabilities[0].operation_kinds,
                  sizeof(reference.operation_kinds));
      assert(session.remote_capability_invoke(0U, &reference,
          UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
          &invoke_id) == UIM_OK);
    }
    assert(session.run_until(200005U) == RuntimeSessionStatus::Ok);
    if (devices > 1U) {
      uim_core_remote_capability_response_v1_t invoke{};
      assert(session.remote_capability_response_next(0U, &invoke) == UIM_OK);
      if (invoke.request_id != invoke_id ||
          invoke.response_kind != UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 ||
          invoke.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
          invoke.result_size != 4U)
        std::cerr << "remote invoke response status=" << invoke.status
                  << " kind=" << invoke.response_kind
                  << " id=" << invoke.request_id << " expected=" << invoke_id
                  << " size=" << invoke.result_size << '\n';
      assert(invoke.request_id == invoke_id &&
             invoke.response_kind == UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 &&
             invoke.status == UIM_CORE_REMOTE_CAPABILITY_STATUS_OK &&
             invoke.result_size == 4U);
      std::memcpy(&remote_value, invoke.result, sizeof(remote_value));
    }

    const RuntimeSessionStats before_close = session.stats();
    assert(before_close.cores_created == devices);
    assert(before_close.cores_started == devices);
    assert(before_close.provider_requests == before_close.provider_responses);
    const std::uint64_t expected_internal = devices > 1U ? 1U : 0U;
    assert(before_close.completions_consumed + expected_internal ==
           before_close.provider_responses);
    assert(before_close.external_completions_consumed ==
           before_close.completions_consumed);
    assert(before_close.internal_completions_consumed == expected_internal);
    if (devices > 1U)
      assert(before_close.network.frames_delivered > 0U);
    else
      assert(before_close.network.frames_delivered == 0U);
    assert(before_close.network.frames_dropped == 0U);
    for (std::size_t i = 0U; i < devices; ++i) {
      TemperatureSample discarded{};
      while (session.take_sample(i, &discarded)) {}
    }
    assert(session.request_stop() == RuntimeSessionStatus::Ok);
    assert(session.close() == RuntimeSessionStatus::Ok);
    const RuntimeSessionStats closed = session.stats();
    assert(closed.cores_closed == devices);
    assert(closed.network.frames_pending == 0U);
    assert(closed.completions_consumed ==
           closed.external_completions_consumed);
    assert(closed.external_completions_consumed ==
           before_close.external_completions_consumed);
    assert(closed.internal_completions_consumed ==
           before_close.internal_completions_consumed);
    const auto wall_end = std::chrono::steady_clock::now();
    const auto wall_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        wall_end - wall_start).count();
    std::cout << "{\"type\":\"remote_network_scale\",\"devices\":"
              << devices << ",\"cores_created\":" << closed.cores_created
              << ",\"cores_closed\":" << closed.cores_closed
              << ",\"neighbor_count_device0\":" << neighbors
              << ",\"provider_requests\":" << closed.provider_requests
              << ",\"provider_responses\":" << closed.provider_responses
              << ",\"completions_consumed\":" << closed.completions_consumed
              << ",\"events_dispatched\":" << closed.events_dispatched
              << ",\"network_frames_accepted\":"
              << closed.network.frames_accepted
              << ",\"network_frames_delivered\":"
              << closed.network.frames_delivered
              << ",\"network_frames_dropped\":"
              << closed.network.frames_dropped
              << ",\"pending_packets_after_close\":"
              << closed.network.frames_pending
              << ",\"wall_ns\":" << wall_ns
              << ",\"remote_query\":\""
              << (devices > 1U ? "ok" : "skipped")
              << "\",\"remote_invoke\":\""
              << (devices > 1U ? "ok" : "skipped")
              << "\",\"remote_value\":" << remote_value
              << ",\"close\":\"ok\"}\n";
  }
}
} // namespace

int main() {
  test_real_core_scale_and_repeatability();
  test_real_core_remote_network_scale();
}
