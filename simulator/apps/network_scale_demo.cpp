#include "runtime_session.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {
using namespace uim::platforms::simulation;

struct Options {
  std::size_t devices = 100U;
  RuntimeTopologyKind topology = RuntimeTopologyKind::FullMesh;
  std::size_t grid_columns = 0U;
  std::vector<std::pair<std::size_t, std::size_t>> links;
};

bool parse_unsigned(const char *text, std::uint64_t *out) {
  if (text == nullptr || out == nullptr || text[0] == '\0' || text[0] == '-')
    return false;
  char *end = nullptr;
  const unsigned long long parsed = std::strtoull(text, &end, 10);
  if (end == text || *end != '\0' ||
      parsed > std::numeric_limits<std::uint64_t>::max())
    return false;
  *out = static_cast<std::uint64_t>(parsed);
  return true;
}

std::uint64_t hash_word(std::uint64_t value, std::uint64_t hash) {
  for (unsigned int shift = 0U; shift < 64U; shift += 8U) {
    hash ^= (value >> shift) & UINT64_C(0xff);
    hash *= UINT64_C(1099511628211);
  }
  return hash;
}

bool parse_topology(const char *text, RuntimeTopologyKind *out) {
  if (text == nullptr || out == nullptr) return false;
  if (std::strcmp(text, "full") == 0) *out = RuntimeTopologyKind::FullMesh;
  else if (std::strcmp(text, "chain") == 0) *out = RuntimeTopologyKind::Chain;
  else if (std::strcmp(text, "ring") == 0) *out = RuntimeTopologyKind::Ring;
  else if (std::strcmp(text, "grid") == 0) *out = RuntimeTopologyKind::Grid;
  else if (std::strcmp(text, "star") == 0) *out = RuntimeTopologyKind::Star;
  else if (std::strcmp(text, "explicit") == 0)
    *out = RuntimeTopologyKind::Explicit;
  else return false;
  return true;
}

const char *topology_name(RuntimeTopologyKind topology) {
  switch (topology) {
  case RuntimeTopologyKind::FullMesh: return "full";
  case RuntimeTopologyKind::Chain: return "chain";
  case RuntimeTopologyKind::Ring: return "ring";
  case RuntimeTopologyKind::Grid: return "grid";
  case RuntimeTopologyKind::Star: return "star";
  case RuntimeTopologyKind::Explicit: return "explicit";
  }
  return "invalid";
}

bool parse_link(const char *text, std::pair<std::size_t, std::size_t> *out) {
  if (text == nullptr || out == nullptr) return false;
  const char *separator = std::strchr(text, ':');
  if (separator == nullptr || separator == text || separator[1] == '\0' ||
      std::strchr(separator + 1, ':') != nullptr)
    return false;
  const std::string left(text, static_cast<std::size_t>(separator - text));
  std::uint64_t source = 0U;
  std::uint64_t destination = 0U;
  if (!parse_unsigned(left.c_str(), &source) ||
      !parse_unsigned(separator + 1, &destination) ||
      source > std::numeric_limits<std::size_t>::max() ||
      destination > std::numeric_limits<std::size_t>::max())
    return false;
  *out = {static_cast<std::size_t>(source),
          static_cast<std::size_t>(destination)};
  return true;
}

bool parse_options(int argc, char **argv, Options *out) {
  if (out == nullptr) return false;
  bool topology_set = false;
  int index = 1;
  if (index < argc && argv[index][0] != '-') {
    std::uint64_t devices = 0U;
    if (!parse_unsigned(argv[index], &devices) || devices == 0U ||
        devices > 100U)
      return false;
    out->devices = static_cast<std::size_t>(devices);
    ++index;
  }
  for (; index < argc; ++index) {
    const char *arg = argv[index];
    if (std::strcmp(arg, "--help") == 0) return false;
    if (std::strcmp(arg, "--devices") == 0 && index + 1 < argc) {
      std::uint64_t devices = 0U;
      if (!parse_unsigned(argv[++index], &devices) || devices == 0U ||
          devices > 100U)
        return false;
      out->devices = static_cast<std::size_t>(devices);
    } else if (std::strcmp(arg, "--topology") == 0 && index + 1 < argc) {
      if (!parse_topology(argv[++index], &out->topology)) return false;
      topology_set = true;
    } else if (std::strcmp(arg, "--grid-columns") == 0 && index + 1 < argc) {
      std::uint64_t columns = 0U;
      if (!parse_unsigned(argv[++index], &columns) || columns == 0U ||
          columns > 100U)
        return false;
      out->grid_columns = static_cast<std::size_t>(columns);
    } else if (std::strcmp(arg, "--link") == 0 && index + 1 < argc) {
      std::pair<std::size_t, std::size_t> link{};
      if (out->links.size() >= 4950U ||
          !parse_link(argv[++index], &link))
        return false;
      out->links.push_back(link);
    } else {
      return false;
    }
  }
  if (!topology_set && !out->links.empty()) return false;
  if (out->topology != RuntimeTopologyKind::Grid && out->grid_columns != 0U)
    return false;
  if (out->topology == RuntimeTopologyKind::Grid &&
      out->grid_columns > out->devices)
    return false;
  if (out->topology == RuntimeTopologyKind::Explicit) {
    for (const auto &[source, destination] : out->links)
      if (source >= out->devices || destination >= out->devices ||
          source == destination)
        return false;
    return true;
  }
  return out->links.empty();
}

std::size_t grid_columns(const Options &options) {
  if (options.grid_columns != 0U) return options.grid_columns;
  std::size_t columns = 1U;
  while (columns < options.devices / columns ||
         (columns == options.devices / columns &&
          options.devices % columns != 0U))
    ++columns;
  return columns;
}

std::size_t topology_edge_count(const Options &options) {
  const std::size_t n = options.devices;
  switch (options.topology) {
  case RuntimeTopologyKind::FullMesh: return n * (n - 1U) / 2U;
  case RuntimeTopologyKind::Chain: return n - 1U;
  case RuntimeTopologyKind::Ring: return n < 2U ? 0U : (n == 2U ? 1U : n);
  case RuntimeTopologyKind::Star: return n - 1U;
  case RuntimeTopologyKind::Grid: {
    const std::size_t columns = grid_columns(options);
    std::size_t edges = 0U;
    for (std::size_t i = 0U; i < n; ++i) {
      if (i % columns + 1U < columns && i + 1U < n) ++edges;
      if (i + columns < n) ++edges;
    }
    return edges;
  }
  case RuntimeTopologyKind::Explicit: return options.links.size();
  }
  return 0U;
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

int fail_session(SimulationRuntimeSession &session, const char *reason) {
  std::fprintf(stderr, "%s\n", reason);
  const RuntimeSessionStatus closed = session.close();
  if (closed != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr,
        "session close remains unresolved (status=%d); preserving Core guard\n",
        static_cast<int>(closed));
    std::fflush(stderr);
    std::exit(EXIT_FAILURE);
  }
  return 1;
}

std::uint64_t elapsed_ns(std::chrono::steady_clock::time_point start,
                         std::chrono::steady_clock::time_point finish) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start)
          .count());
}

} // namespace

int main(int argc, char **argv) {
  Options options{};
  if (!parse_options(argc, argv, &options)) {
    std::fprintf(stderr,
        "usage: network_scale_demo [device_count] [--devices 1..100] "
        "[--topology full|chain|ring|grid|star|explicit] "
        "[--grid-columns N] [--link SOURCE:DEST ...]\n"
        "Explicit links are 0-based undirected pairs; repeated links are invalid.\n");
    return 2;
  }

  RuntimeSessionConfig config{};
  config.device_count = options.devices;
  config.topology = options.topology;
  config.grid_columns = options.grid_columns;
  config.topology_links = options.links;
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
  const std::size_t edges = topology_edge_count(options);
  config.network_packet_capacity = options.topology ==
          RuntimeTopologyKind::FullMesh
      ? options.devices * options.devices + options.devices
      : std::max<std::size_t>(256U, 2U * edges + 32U);

  std::size_t caller = 0U;
  std::size_t provider = 0U;
  bool remote_enabled = options.devices > 1U;
  if (options.topology == RuntimeTopologyKind::Explicit) {
    remote_enabled = remote_enabled && !options.links.empty();
    if (remote_enabled) {
      caller = options.links.front().first;
      provider = options.links.front().second;
    }
  } else if (remote_enabled) {
    provider = 1U;
  }
  if (remote_enabled)
    config.remote_capability_grants.emplace_back(caller, provider);

  const auto total_start = std::chrono::steady_clock::now();
  auto phase_start = total_start;
  SimulationRuntimeSession session;
  if (session.open(config) != RuntimeSessionStatus::Ok)
    return fail_session(session, "session open failed");
  const std::uint64_t initialize_ns = elapsed_ns(
      phase_start, std::chrono::steady_clock::now());

  phase_start = std::chrono::steady_clock::now();
  if (session.run_until(2U) != RuntimeSessionStatus::Ok)
    return fail_session(session, "initial network discovery failed");
  std::uint64_t neighbors = 0U;
  std::size_t direct_peers = 0U;
  if (session.identity_neighbor_count(0U, &neighbors) != UIM_OK ||
      !session.network_direct_peer_count(0U, &direct_peers) ||
      neighbors != direct_peers) {
    char reason[128]{};
    std::snprintf(reason, sizeof(reason),
        "identity discovery mismatch: discovered=%llu direct=%zu",
        static_cast<unsigned long long>(neighbors), direct_peers);
    return fail_session(session, reason);
  }
  const std::uint64_t identity_discovery_ns = elapsed_ns(
      phase_start, std::chrono::steady_clock::now());

  phase_start = std::chrono::steady_clock::now();
  std::uint64_t query_id = 0U;
  std::uint64_t invoke_id = 0U;
  std::uint32_t remote_value = 0U;
  if (remote_enabled) {
    if (session.remote_capability_query(caller, provider, 0U, &query_id) != UIM_OK ||
        session.run_until(5U) != RuntimeSessionStatus::Ok)
      return fail_session(session, "remote Capability query failed");
    uim_core_remote_capability_response_v1_t query{};
    if (session.remote_capability_response_next(caller, &query) != UIM_OK ||
        query.request_id != query_id ||
        query.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
        query.capability_count != 1U)
      return fail_session(session, "remote Capability query response invalid");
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
    if (session.remote_capability_invoke(caller, &reference,
            UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1,
            &invoke_id) != UIM_OK ||
        session.run_until(200005U) != RuntimeSessionStatus::Ok)
      return fail_session(session, "remote Capability invoke failed");
    uim_core_remote_capability_response_v1_t invoke{};
    if (session.remote_capability_response_next(caller, &invoke) != UIM_OK ||
        invoke.request_id != invoke_id ||
        invoke.response_kind != UIM_CORE_REMOTE_CAPABILITY_RESPONSE_INVOKE_V1 ||
        invoke.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
        invoke.result_size != sizeof(remote_value))
      return fail_session(session, "remote Capability invoke response invalid");
    std::memcpy(&remote_value, invoke.result, sizeof(remote_value));
  } else if (session.run_until(200005U) != RuntimeSessionStatus::Ok) {
    return fail_session(session, "local sampling run failed");
  }
  const std::uint64_t business_ns = elapsed_ns(
      phase_start, std::chrono::steady_clock::now());

  RuntimeSessionStats stats = session.stats();
  const RuntimeSessionResourceMetrics resources = session.resource_metrics();
  if (stats.cores_created != options.devices ||
      stats.cores_started != options.devices ||
      stats.network.frames_dropped != 0U)
    return fail_session(session,
        "Core or network counters violate expected closure");
  for (std::size_t i = 0U; i < options.devices; ++i) {
    TemperatureSample sample{};
    while (session.take_sample(i, &sample)) {}
  }
  const auto close_start = std::chrono::steady_clock::now();
  if (session.request_stop() != RuntimeSessionStatus::Ok ||
      session.close() != RuntimeSessionStatus::Ok)
    return fail_session(session, "session stop/close failed");
  const std::uint64_t close_ns = elapsed_ns(
      close_start, std::chrono::steady_clock::now());
  stats = session.stats();
  if (stats.cores_closed != options.devices || stats.network.frames_pending != 0U)
    return fail_session(session, "session did not fully close");
  const std::uint64_t wall_ns = elapsed_ns(
      total_start, std::chrono::steady_clock::now());

  std::uint64_t digest = UINT64_C(14695981039346656037);
  digest = hash_word(options.devices, digest);
  digest = hash_word(static_cast<std::uint64_t>(options.topology), digest);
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
  if (options.topology == RuntimeTopologyKind::Explicit)
    for (const auto &[source, destination] : options.links) {
      digest = hash_word(source, digest);
      digest = hash_word(destination, digest);
    }

  std::printf(
      "{\"cores\":%zu,\"topology\":\"%s\",\"topology_edges\":%zu,"
      "\"cores_created\":%zu,\"cores_closed\":%zu,"
      "\"neighbors_core0\":%llu,\"remote_query\":\"%s\","
      "\"remote_invoke\":\"%s\",\"remote_read_milli_c\":%u,"
      "\"remote_query_id\":%llu,\"remote_invoke_id\":%llu,"
      "\"provider_requests\":%llu,\"provider_responses\":%llu,"
      "\"completions_consumed\":%llu,"
      "\"completion_consumptions_external\":%llu,"
      "\"completion_consumptions_internal\":%llu,"
      "\"samples_produced\":%llu,"
      "\"events_dispatched\":%llu,\"frames_accepted\":%llu,"
      "\"frames_delivered\":%llu,\"frames_dropped\":%llu,"
      "\"frames_pending\":%zu,\"frames_pending_peak\":%zu,"
      "\"frame_bytes_pending\":%llu,"
      "\"frame_bytes_pending_peak\":%llu,"
      "\"maximum_frame_size_bytes\":%zu,"
      "\"network_packet_capacity\":%zu,"
      "\"core_allocator_peak_sum_bytes\":%llu,"
      "\"process_peak_rss_bytes\":%llu,\"wall_ns\":%llu,"
      "\"memory_bytes\":{\"core_allocator_current\":%llu,"
      "\"core_allocator_peak_sum\":%llu,\"host_owned_estimate\":%llu,"
      "\"des_owned_estimate\":%llu,\"hal_owned_estimate\":%llu,"
      "\"virtual_network_owned_estimate\":%llu,"
      "\"other_owned_estimate\":%llu,\"accounted_owned_estimate\":%llu,"
      "\"process_peak_rss\":%llu},"
      "\"phase_wall_ns\":{\"initialize\":%llu,"
      "\"identity_discovery\":%llu,\"business\":%llu,"
      "\"shutdown\":%llu,\"total\":%llu},"
      "\"deterministic_digest\":\"%016llx\",\"close\":\"ok\"}\n",
      options.devices, topology_name(options.topology), edges,
      stats.cores_created, stats.cores_closed,
      static_cast<unsigned long long>(neighbors),
      remote_enabled ? "ok" : "skipped", remote_enabled ? "ok" : "skipped",
      remote_value,
      static_cast<unsigned long long>(query_id),
      static_cast<unsigned long long>(invoke_id),
      static_cast<unsigned long long>(stats.provider_requests),
      static_cast<unsigned long long>(stats.provider_responses),
      static_cast<unsigned long long>(stats.completions_consumed),
      static_cast<unsigned long long>(stats.external_completions_consumed),
      static_cast<unsigned long long>(stats.internal_completions_consumed),
      static_cast<unsigned long long>(stats.samples_produced),
      static_cast<unsigned long long>(stats.events_dispatched),
      static_cast<unsigned long long>(stats.network.frames_accepted),
      static_cast<unsigned long long>(stats.network.frames_delivered),
      static_cast<unsigned long long>(stats.network.frames_dropped),
      stats.network.frames_pending,
      stats.network.frames_pending_peak,
      static_cast<unsigned long long>(stats.network.frame_bytes_pending),
      static_cast<unsigned long long>(stats.network.frame_bytes_pending_peak),
      stats.network.maximum_frame_size_bytes,
      config.network_packet_capacity,
      static_cast<unsigned long long>(resources.core_allocator_peak_sum_bytes),
      static_cast<unsigned long long>(peak_rss_bytes()),
      static_cast<unsigned long long>(wall_ns),
      static_cast<unsigned long long>(resources.core_allocator_current_bytes),
      static_cast<unsigned long long>(resources.core_allocator_peak_sum_bytes),
      static_cast<unsigned long long>(resources.host_owned_storage_bytes),
      static_cast<unsigned long long>(resources.des_owned_storage_bytes),
      static_cast<unsigned long long>(resources.hal_owned_storage_bytes),
      static_cast<unsigned long long>(
          resources.virtual_network_owned_storage_bytes),
      static_cast<unsigned long long>(resources.other_owned_storage_bytes),
      static_cast<unsigned long long>(resources.accounted_owned_storage_bytes),
      static_cast<unsigned long long>(peak_rss_bytes()),
      static_cast<unsigned long long>(initialize_ns),
      static_cast<unsigned long long>(identity_discovery_ns),
      static_cast<unsigned long long>(business_ns),
      static_cast<unsigned long long>(close_ns),
      static_cast<unsigned long long>(wall_ns),
      static_cast<unsigned long long>(digest));
  return 0;
}
