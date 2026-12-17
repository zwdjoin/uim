#include "runtime_session.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sys/resource.h>

namespace {
using namespace uim::platforms::simulation;

std::uint64_t hash_word(std::uint64_t value, std::uint64_t hash) {
  for (unsigned int shift = 0U; shift < 64U; shift += 8U) {
    hash ^= (value >> shift) & UINT64_C(0xff);
    hash *= UINT64_C(1099511628211);
  }
  return hash;
}

std::uint64_t peak_rss_bytes() {
  struct rusage usage {};
  if (getrusage(RUSAGE_SELF, &usage) != 0 || usage.ru_maxrss < 0)
    return 0U;
#if defined(__APPLE__)
  return static_cast<std::uint64_t>(usage.ru_maxrss);
#else
  return static_cast<std::uint64_t>(usage.ru_maxrss) * UINT64_C(1024);
#endif
}

bool parse_devices(const char *text, std::size_t *out) {
  if (text == nullptr || out == nullptr) return false;
  char *end = nullptr;
  const unsigned long long parsed = std::strtoull(text, &end, 10);
  if (text[0] == '\0' || end == text || *end != '\0' ||
      parsed > 100U || parsed == 0U ||
      (parsed != 1U && parsed != 2U && parsed != 10U && parsed != 100U))
    return false;
  *out = static_cast<std::size_t>(parsed);
  return true;
}

int fail_session(SimulationRuntimeSession &session, const char *reason) {
  std::fprintf(stderr, "%s\n", reason);
  const RuntimeSessionStatus closed = session.close();
  if (closed != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr,
        "session close remains unresolved (status=%d); preserving Core guard\n",
        static_cast<int>(closed));
    std::fflush(stderr);
    /* Do not unwind the Session destructor after a safe-close refusal. */
    std::exit(EXIT_FAILURE);
  }
  return 1;
}
} // namespace

int main(int argc, char **argv) {
  std::size_t devices = 100U;
  if (argc > 2 || (argc == 2 && !parse_devices(argv[1], &devices))) {
    std::fprintf(stderr, "usage: network_scale_demo [1|2|10|100]\n");
    return 2;
  }

  RuntimeSessionConfig config{};
  config.device_count = devices;
  config.time_domain_id = 51U;
  config.epoch_id = 9U;
  config.period_ns = 100000U;
  config.sample_capacity_per_device = 4U;
  config.network_enabled = true;
  config.identity_enabled = true;
  config.remote_capability_enabled = true;
  config.identity_hello_interval_ns = 1000000U;
  config.identity_neighbor_lease_ns = 5000000U;
  config.remote_capability_timeout_ns = 300000U;
  config.message_queue_capacity_per_core = 128U;
  config.network_packet_capacity = devices * devices + devices;
  if (devices > 1U) config.remote_capability_grants.emplace_back(0U, 1U);

  const auto start = std::chrono::steady_clock::now();
  SimulationRuntimeSession session;
  if (session.open(config) != RuntimeSessionStatus::Ok) {
    char reason[96]{};
    std::snprintf(reason, sizeof(reason),
                  "session open failed for %zu Core instances", devices);
    return fail_session(session, reason);
  }
  if (session.run_until(2U) != RuntimeSessionStatus::Ok) {
    return fail_session(session, "initial network discovery failed");
  }
  std::uint64_t neighbors = 0U;
  if (session.identity_neighbor_count(0U, &neighbors) != UIM_OK ||
      neighbors != devices - 1U) {
    char reason[96]{};
    std::snprintf(reason, sizeof(reason), "unexpected neighbor count: %llu",
                  static_cast<unsigned long long>(neighbors));
    return fail_session(session, reason);
  }

  std::uint64_t query_id = 0U;
  std::uint64_t invoke_id = 0U;
  std::uint32_t remote_value = 0U;
  if (devices > 1U) {
    if (session.remote_capability_query(0U, 1U, 0U, &query_id) != UIM_OK ||
        session.run_until(5U) != RuntimeSessionStatus::Ok) {
      return fail_session(session, "remote Capability query failed");
    }
    uim_core_remote_capability_response_v1_t query{};
    if (session.remote_capability_response_next(0U, &query) != UIM_OK ||
        query.request_id != query_id ||
        query.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
        query.capability_count != 1U) {
      return fail_session(session, "remote Capability query response invalid");
    }
    uim_remote_capability_reference_v1_t reference{};
    reference.struct_size = sizeof(reference);
    reference.abi_version = UIM_CORE_REMOTE_CAPABILITY_ABI_VERSION_1;
    std::memcpy(reference.device_id, query.source_device_id,
                sizeof(reference.device_id));
    reference.session_generation = query.source_session_generation;
    reference.remote_token = query.capabilities[0].remote_token;
    reference.capability_kind = query.capabilities[0].capability_kind;
    reference.operation_kind_count = query.capabilities[0].operation_kind_count;
    std::memcpy(reference.operation_kinds, query.capabilities[0].operation_kinds,
                sizeof(reference.operation_kinds));
    if (session.remote_capability_invoke(0U, &reference,
            UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
            &invoke_id) != UIM_OK ||
        session.run_until(200005U) != RuntimeSessionStatus::Ok) {
      return fail_session(session, "remote Capability invoke failed");
    }
    uim_core_remote_capability_response_v1_t invoke{};
    if (session.remote_capability_response_next(0U, &invoke) != UIM_OK ||
        invoke.request_id != invoke_id ||
        invoke.response_kind != UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 ||
        invoke.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
        invoke.result_size != sizeof(remote_value)) {
      return fail_session(session, "remote Capability invoke response invalid");
    }
    std::memcpy(&remote_value, invoke.result, sizeof(remote_value));
  }

  RuntimeSessionStats stats = session.stats();
  if (stats.cores_created != devices || stats.cores_started != devices ||
      stats.network.frames_dropped != 0U) {
    return fail_session(session,
        "Core or network counters violate expected closure");
  }
  for (std::size_t i = 0U; i < devices; ++i) {
    TemperatureSample sample{};
    while (session.take_sample(i, &sample)) {}
  }
  if (session.request_stop() != RuntimeSessionStatus::Ok ||
      session.close() != RuntimeSessionStatus::Ok) {
    return fail_session(session, "session stop/close failed");
  }
  stats = session.stats();
  if (stats.cores_closed != devices || stats.network.frames_pending != 0U) {
    return fail_session(session, "session did not fully close");
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now() - start).count();
  std::uint64_t digest = UINT64_C(14695981039346656037);
  digest = hash_word(devices, digest);
  digest = hash_word(neighbors, digest);
  digest = hash_word(query_id, digest);
  digest = hash_word(invoke_id, digest);
  digest = hash_word(remote_value, digest);
  digest = hash_word(stats.events_dispatched, digest);
  digest = hash_word(stats.provider_requests, digest);
  digest = hash_word(stats.provider_responses, digest);
  digest = hash_word(stats.network.frames_accepted, digest);
  digest = hash_word(stats.network.frames_delivered, digest);
  digest = hash_word(stats.network.frames_dropped, digest);
  std::printf(
      "{\"cores\":%zu,\"cores_created\":%zu,\"cores_closed\":%zu,"
      "\"neighbors_core0\":%llu,\"remote_query_id\":%llu,"
      "\"remote_invoke_id\":%llu,\"remote_read_milli_c\":%u,"
      "\"provider_requests\":%llu,\"provider_responses\":%llu,"
      "\"completions_consumed\":%llu,"
      "\"events_dispatched\":%llu,\"frames_accepted\":%llu,"
      "\"frames_delivered\":%llu,\"frames_dropped\":%llu,"
      "\"frames_pending\":%zu,\"core_allocator_peak_sum_bytes\":%llu,"
      "\"process_peak_rss_bytes\":%llu,"
      "\"wall_ns\":%lld,\"deterministic_digest\":\"%016llx\","
      "\"close\":\"ok\"}\n",
      devices, stats.cores_created, stats.cores_closed,
      static_cast<unsigned long long>(neighbors),
      static_cast<unsigned long long>(query_id),
      static_cast<unsigned long long>(invoke_id), remote_value,
      static_cast<unsigned long long>(stats.provider_requests),
      static_cast<unsigned long long>(stats.provider_responses),
      static_cast<unsigned long long>(stats.completions_consumed),
      static_cast<unsigned long long>(stats.events_dispatched),
      static_cast<unsigned long long>(stats.network.frames_accepted),
      static_cast<unsigned long long>(stats.network.frames_delivered),
      static_cast<unsigned long long>(stats.network.frames_dropped),
      stats.network.frames_pending,
      static_cast<unsigned long long>(stats.sum_core_allocator_peak_bytes),
      static_cast<unsigned long long>(peak_rss_bytes()),
      static_cast<long long>(elapsed),
      static_cast<unsigned long long>(digest));
  return 0;
}
