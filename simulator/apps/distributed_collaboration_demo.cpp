#include "collaboration.hpp"
#include "runtime_session.hpp"
#include "scenario_config.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <limits>
#include <optional>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

namespace {

constexpr std::uint32_t kStopDrainAttemptLimit = 1000U;
constexpr std::uint32_t kStopDrainEventBatchLimit = 32U;
using namespace uim::platforms::simulation;
using namespace uim::simulator::apps;

struct Options {
  std::size_t devices = 2U;
  std::size_t tasks = 0U;
  RuntimeTopologyKind topology = RuntimeTopologyKind::FullMesh;
  std::optional<std::size_t> executor;
  std::vector<std::pair<std::size_t, std::size_t>> topology_links;
  std::optional<ScenarioConfig> scenario;
};

template <typename T>
bool parse_integer(std::string_view text, T *out) noexcept {
  if (out == nullptr || text.empty()) return false;
  T value{};
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
    return false;
  *out = value;
  return true;
}

bool parse_topology(std::string_view value, RuntimeTopologyKind *out) {
  if (out == nullptr) return false;
  if (value == "full") *out = RuntimeTopologyKind::FullMesh;
  else if (value == "chain") *out = RuntimeTopologyKind::Chain;
  else if (value == "ring") *out = RuntimeTopologyKind::Ring;
  else if (value == "grid") *out = RuntimeTopologyKind::Grid;
  else if (value == "star") *out = RuntimeTopologyKind::Star;
  else if (value == "explicit") *out = RuntimeTopologyKind::Explicit;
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

bool parse_options(int argc, char **argv, Options *out) {
  if (out == nullptr) return false;
  bool tasks_set = false;
  bool topology_set = false;
  bool legacy_option_seen = false;
  for (int i = 1; i < argc; ++i) {
    const std::string_view key(argv[i]);
    if (key == "--help") return false;
    if (key == "--scenario") {
      if (out->scenario.has_value() || legacy_option_seen ||
          i + 1 >= argc)
        return false;
      ScenarioConfig scenario{};
      std::string error;
      if (!load_scenario_file(argv[++i], &scenario, &error)) {
        std::fprintf(stderr, "scenario rejected: %s\n", error.c_str());
        return false;
      }
      out->devices = scenario.session.device_count;
      out->tasks = scenario.task_count;
      out->topology = scenario.session.topology;
      out->scenario = std::move(scenario);
      continue;
    }
    if (out->scenario.has_value()) return false;
    if (i + 1 >= argc) return false;
    const std::string_view value(argv[++i]);
    if (key == "--devices") {
      legacy_option_seen = true;
      if (!parse_integer(value, &out->devices) || out->devices == 0U ||
          out->devices > 100U) return false;
    } else if (key == "--tasks") {
      legacy_option_seen = true;
      if (!parse_integer(value, &out->tasks) || out->tasks > 16U) return false;
      tasks_set = true;
    } else if (key == "--topology") {
      legacy_option_seen = true;
      if (!parse_topology(value, &out->topology)) return false;
      topology_set = true;
    } else if (key == "--executor") {
      legacy_option_seen = true;
      std::size_t executor = 0U;
      if (!parse_integer(value, &executor)) return false;
      out->executor = executor;
    } else if (key == "--link") {
      legacy_option_seen = true;
      const std::size_t separator = value.find(':');
      std::size_t first = 0U;
      std::size_t second = 0U;
      if (separator == std::string_view::npos ||
          !parse_integer(value.substr(0U, separator), &first) ||
          !parse_integer(value.substr(separator + 1U), &second) ||
          first == second)
        return false;
      out->topology_links.emplace_back(first, second);
    } else {
      return false;
    }
  }
  if (out->scenario.has_value()) return true;
  if (!tasks_set && out->devices > 1U)
    out->tasks = std::min<std::size_t>(8U, out->devices - 1U);
  if (!topology_set)
    out->topology = out->devices <= 3U
        ? RuntimeTopologyKind::Chain : RuntimeTopologyKind::Star;
  if ((out->executor.has_value() &&
       (*out->executor == 0U || *out->executor >= out->devices ||
        out->tasks != 1U)) ||
      (out->topology == RuntimeTopologyKind::Explicit &&
       out->topology_links.empty()) ||
      (out->topology != RuntimeTopologyKind::Explicit &&
       !out->topology_links.empty()))
    return false;
  for (const auto &link : out->topology_links)
    if (link.first >= out->devices || link.second >= out->devices)
      return false;
  return out->tasks <= out->devices - 1U;
}

std::uint64_t peak_rss_bytes() {
  struct rusage usage {};
  if (getrusage(RUSAGE_SELF, &usage) != 0 || usage.ru_maxrss < 0) return 0U;
#if defined(__APPLE__)
  return static_cast<std::uint64_t>(usage.ru_maxrss);
#else
  return static_cast<std::uint64_t>(usage.ru_maxrss) * UINT64_C(1024);
#endif
}

std::uint64_t elapsed_ns(std::chrono::steady_clock::time_point start,
                         std::chrono::steady_clock::time_point finish) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start)
          .count());
}

std::uint64_t hash_word(std::uint64_t value, std::uint64_t hash) {
  for (unsigned int shift = 0U; shift < 64U; shift += 8U) {
    hash ^= (value >> shift) & UINT64_C(0xff);
    hash *= UINT64_C(1099511628211);
  }
  return hash;
}

RuntimeSessionStatus advance_stop_drain(
    SimulationRuntimeSession &session,
    std::uint32_t *remaining_event_batches,
    std::uint32_t *drain_batch_count = nullptr) {
  if (remaining_event_batches == nullptr || *remaining_event_batches == 0U)
    return RuntimeSessionStatus::EventBudgetExhausted;
  const std::uint64_t now_ns = session.now_ns();
  const std::uint64_t window_ns = session.stop_drain_window_ns();
  if (window_ns == 0U) return RuntimeSessionStatus::InvalidState;
  if (window_ns > UINT64_MAX - now_ns)
    return RuntimeSessionStatus::InvalidArgument;
  const std::uint64_t drain_end_ns = now_ns + window_ns;
  while (*remaining_event_batches > 0U) {
    --(*remaining_event_batches);
    if (drain_batch_count != nullptr &&
        *drain_batch_count != std::numeric_limits<std::uint32_t>::max())
      ++(*drain_batch_count);
    const RuntimeSessionStatus status = session.run_until(drain_end_ns);
    if (status != RuntimeSessionStatus::EventBudgetExhausted) return status;
  }
  return RuntimeSessionStatus::EventBudgetExhausted;
}

int fail(SimulationRuntimeSession &session, const char *message,
         std::uint32_t remaining_event_batches =
             kStopDrainEventBatchLimit) {
  std::fprintf(stderr, "%s\n", message);
  RuntimeSessionStatus stop_status = session.request_stop();
  for (std::uint32_t attempt = 0U;
       stop_status == RuntimeSessionStatus::Busy &&
       attempt < kStopDrainAttemptLimit; ++attempt) {
    TemperatureSample sample{};
    for (std::size_t device = 0U; device < 100U; ++device)
      while (session.take_sample(device, &sample)) {}
    if (advance_stop_drain(session, &remaining_event_batches) !=
        RuntimeSessionStatus::Ok)
      break;
    stop_status = session.request_stop();
  }
  TemperatureSample final_sample{};
  for (std::size_t device = 0U; device < 100U; ++device)
    while (session.take_sample(device, &final_sample)) {}
  RuntimeSessionStatus close_status = stop_status == RuntimeSessionStatus::Ok
      ? session.close() : RuntimeSessionStatus::Busy;
  for (std::uint32_t attempt = 0U;
       close_status == RuntimeSessionStatus::Busy && attempt < 1000U;
       ++attempt) {
    for (std::size_t device = 0U; device < 100U; ++device)
      while (session.take_sample(device, &final_sample)) {}
    close_status = session.close();
    if (close_status != RuntimeSessionStatus::Busy) break;
    if (advance_stop_drain(session, &remaining_event_batches) !=
        RuntimeSessionStatus::Ok)
      break;
  }
  if (close_status != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "close unresolved (stop=%d close=%d); Core safety guard retained\n",
                 static_cast<int>(stop_status), static_cast<int>(close_status));
    std::fflush(stderr);
    std::exit(EXIT_FAILURE);
  }
  return 1;
}

bool read_task_state(SimulationRuntimeSession &session,
                     const uim_task_id_v1_t &id, std::uint32_t *state) {
  uim_task_view_v1_t view{};
  view.struct_size = sizeof(view);
  view.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
  return session.task_query(0U, &id, &view) == UIM_OK && state != nullptr &&
         ((*state = view.state), true);
}

std::uint64_t hash_text(std::string_view text) {
  std::uint64_t hash = UINT64_C(14695981039346656037);
  for (const unsigned char byte : text) {
    hash ^= byte;
    hash *= UINT64_C(1099511628211);
  }
  return hash;
}

const char *event_name(ScenarioEventKind kind) {
  switch (kind) {
  case ScenarioEventKind::LinkDown: return "link_down";
  case ScenarioEventKind::LinkUp: return "link_up";
  case ScenarioEventKind::DeviceOffline: return "device_offline";
  case ScenarioEventKind::DeviceOnline: return "device_online";
  case ScenarioEventKind::DeviceSleep: return "sleep";
  }
  return "invalid";
}

struct Stopped {};

void observe(Observer observer, SimulationRuntimeSession &session,
             const ScenarioConfig &scenario) {
  if (observer && !observer(session, scenario)) {
    const auto now = session.now_ns();
    fail(session, "stop requested");
    const auto stats = session.stats();
    std::printf("{\"type\":\"result\",\"time_ns\":%llu,\"stopped\":true,"
                "\"cores_created\":%zu,\"cores_closed\":%zu}\n",
                static_cast<unsigned long long>(now),
                stats.cores_created, stats.cores_closed);
    throw Stopped{};
  }
}

} // namespace

const char *uim::simulator::apps::capability_name(std::uint32_t kind) {
  switch (kind) {
  case UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1:
    return "temperature.v1";
  case UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1:
    return "humidity.v1";
  case UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1:
    return "pressure.v1";
  default: return "unknown";
  }
}

namespace {
const char *measurement_unit(std::uint32_t kind) {
  switch (kind) {
  case UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1:
    return "milli_celsius";
  case UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1:
    return "milli_percent";
  case UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1:
    return "pascal";
  default: return "unknown";
  }
}

RuntimeSessionStatus run_scenario_until(SimulationRuntimeSession &session,
                                       const ScenarioConfig &scenario,
                                       std::size_t *next_event,
                                       std::uint64_t end_ns,
                                       std::uint64_t *digest, Observer observer,
                                       ControlBoundary control,
                                       void* control_context) {
  if (next_event == nullptr || digest == nullptr)
    return RuntimeSessionStatus::InvalidArgument;
  auto* control_state = static_cast<ControlContext*>(control_context);
  while (*next_event < scenario.events.size() &&
         scenario.events[*next_event].time_ns <= end_ns) {
    const ScenarioEvent &event = scenario.events[*next_event];
    if (event.time_ns < session.now_ns())
      return RuntimeSessionStatus::ClockRegression;
    const bool scenario_boundary = true;
    RuntimeSessionStatus status = session.run_until(
        event.time_ns, control, control_context, event.time_ns,
        scenario_boundary);
    if (status != RuntimeSessionStatus::Ok) return status;
    bool accepted = false;
    const char *result = "ok";
    switch (event.kind) {
    case ScenarioEventKind::LinkDown:
    case ScenarioEventKind::LinkUp: {
      const bool up = event.kind == ScenarioEventKind::LinkUp;
      accepted = session.set_link(event.first, event.second, up) &&
                 session.set_link(event.second, event.first, up);
      break;
    }
    case ScenarioEventKind::DeviceOffline:
    case ScenarioEventKind::DeviceOnline:
      accepted = session.set_device_network_online(event.first,
          event.kind == ScenarioEventKind::DeviceOnline);
      break;
    case ScenarioEventKind::DeviceSleep:
      status = session.request_device_sleep(event.first, event.duration_ns);
      accepted = status == RuntimeSessionStatus::Ok;
      if (status == RuntimeSessionStatus::Busy) result = "busy_veto";
      else if (status != RuntimeSessionStatus::Ok)
        return status;
      break;
    }
    if (event.kind != ScenarioEventKind::DeviceSleep && !accepted)
      return RuntimeSessionStatus::HostError;
    *digest = hash_word(static_cast<std::uint64_t>(event.kind), *digest);
    *digest = hash_word(event.time_ns, *digest);
    *digest = hash_word(event.first, *digest);
    *digest = hash_word(event.second, *digest);
    *digest = hash_word(event.duration_ns, *digest);
    *digest = hash_word(accepted ? 1U : 0U, *digest);
    if (observer)
      std::printf("{\"type\":\"event\",\"first\":%zu,\"second\":%zu,",
                  event.first, event.second);
    else
      std::printf("{\"type\":\"scenario_event\",");
    std::printf("\"sequence\":%zu,"
                "\"time_ns\":%llu,\"kind\":\"%s\",\"result\":\"%s\"}\n",
                event.input_sequence,
                static_cast<unsigned long long>(event.time_ns),
                event_name(event.kind), result);
    ++*next_event;
    observe(observer, session, scenario);
  }
  if (control_state != nullptr && control_state->scenario_event_pending) {
    control_state->scenario_event_pending = false;
    std::uint64_t active_end = session.now_ns();
    if (control != nullptr && !control(session.now_ns(), UINT64_MAX, end_ns,
                                       end_ns, false, &active_end,
                                       control_state))
      return RuntimeSessionStatus::Busy;
  }
  const std::uint64_t scenario_end = scenario.session.initial_time_ns +
      scenario.duration_ns;
  const std::uint64_t safe_end = *next_event < scenario.events.size()
      ? std::max(end_ns, scenario.events[*next_event].time_ns)
      : std::max(end_ns, scenario_end);
  const bool has_scenario_boundary = *next_event < scenario.events.size();
  if (session.now_ns() >= end_ns) return RuntimeSessionStatus::Ok;
  const RuntimeSessionStatus status = session.run_until(
      end_ns, control, control_context, safe_end, has_scenario_boundary);
  if (status == RuntimeSessionStatus::Ok && control_state != nullptr &&
      control_state->scenario_event_pending &&
      *next_event < scenario.events.size() &&
      scenario.events[*next_event].time_ns <= session.now_ns())
    return run_scenario_until(session, scenario, next_event,
        std::max(end_ns, session.now_ns()), digest, observer, control,
        control_context);
  return status;
}

} // namespace

int uim::simulator::apps::run_collaboration(int argc, char **argv,
                                          Observer observer,
                                          ControlBoundary control,
                                          void* control_context) try {
  Options options{};
  if (!parse_options(argc, argv, &options)) {
    std::fprintf(stderr,
        "usage: distributed_collaboration_demo [--devices 1..100] "
        "[--tasks 0..16] [--topology full|chain|ring|grid|star|explicit] "
        "[--executor DEVICE (requires one task)] [--link A:B ...] "
        "| --scenario <versioned-json-file>\n"
        "With one device, tasks default to zero; otherwise up to eight "
        "remote temperature tasks are created.\n");
    return 2;
  }

  RuntimeSessionConfig config{};
  if (options.scenario.has_value()) {
    config = options.scenario->session;
  } else {
    config.device_count = options.devices;
    config.topology = options.devices == 1U
        ? RuntimeTopologyKind::FullMesh : options.topology;
    config.topology_links = options.topology_links;
    config.period_ns = 100U;
    config.sample_capacity_per_device = 64U;
    config.max_events_per_run = 100000U;
    config.network_enabled = options.devices > 1U;
    config.identity_enabled = options.devices > 1U;
    config.routing_enabled = options.devices > 1U;
    config.remote_capability_enabled = options.devices > 1U;
    config.resource_management_enabled = options.devices > 1U;
    config.task_management_enabled = options.devices > 1U;
    config.identity_hello_interval_ns = options.devices <= 3U
        ? 10U : UINT64_C(1000000);
    config.route_max_hops = std::min<std::uint64_t>(
        UINT8_MAX, static_cast<std::uint64_t>(options.devices - 1U));
    config.identity_neighbor_lease_ns = UINT64_C(5000000);
    config.network_latency_ns = 1U;
    config.remote_capability_timeout_ns = UINT64_C(1000000000);
    config.route_lease_ns = UINT64_C(1000000000);
    config.route_pending_timeout_ns = UINT64_C(1000000000);
    config.virtual_energy.tx_uj_per_frame = 1U;
    config.virtual_energy.rx_uj_per_delivered_frame = 1U;
    config.resource_cache_ttl_ns = UINT64_C(1000000000);
    config.resource_request_timeout_ns = UINT64_C(1000000000);
    config.resource_cache_capacity_per_device =
        std::max<std::size_t>(16U, std::min<std::size_t>(100U, options.devices));
    config.resource_response_capacity_per_device = 8U;
    config.resource_max_in_flight_per_device = 4U;
    config.task_capacity_per_device = 16U;
    config.network_packet_capacity = options.topology ==
            RuntimeTopologyKind::FullMesh
        ? options.devices * options.devices + options.devices
        : std::max<std::size_t>(256U, options.devices * 4U);
    config.remote_capability_grants.reserve(options.devices - 1U);
    config.resource_query_grants.reserve(options.devices - 1U);
    for (std::size_t peer = 1U; peer < options.devices; ++peer) {
      config.remote_capability_grants.emplace_back(0U, peer);
      config.resource_query_grants.emplace_back(0U, peer);
    }
  }

  SimulationRuntimeSession session;
  const auto wall_start = std::chrono::steady_clock::now();
  auto phase_start = wall_start;
  const RuntimeSessionStatus open_status = session.open(config);
  if (open_status != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "session open failed status=%d\n",
                 static_cast<int>(open_status));
    return 1;
  }
  std::uint64_t scenario_input_digest = 0U;
  std::uint64_t scenario_event_digest = UINT64_C(14695981039346656037);
  std::size_t next_scenario_event = 0U;
  auto advance_to = [&](std::uint64_t end_ns) {
    if (!options.scenario.has_value())
      return session.run_until(end_ns, control, control_context);
    const auto status = run_scenario_until(session, *options.scenario,
        &next_scenario_event, end_ns, &scenario_event_digest, observer,
        control, control_context);
    if (status == RuntimeSessionStatus::Busy && observer)
      observe(observer, session, *options.scenario);
    if (status == RuntimeSessionStatus::Ok)
      observe(observer, session, *options.scenario);
    return status;
  };
  if (options.scenario.has_value()) {
    const ScenarioConfig &scenario = *options.scenario;
    scenario_input_digest = hash_text(scenario.canonical_json);
    for (std::size_t device = 0U; device < scenario.device_initially_online.size();
         ++device) {
      if (scenario.device_initially_online[device] == 0U &&
          !session.set_device_network_online(device, false))
        return fail(session, "configured initial offline state could not be applied");
    }
    char input_digest_text[17]{};
    std::snprintf(input_digest_text, sizeof(input_digest_text), "%016llx",
        static_cast<unsigned long long>(scenario_input_digest));
    if (observer)
      std::printf("{\"type\":\"event\",\"time_ns\":%llu,\"kind\":\"scenario_loaded\",",
                  static_cast<unsigned long long>(session.now_ns()));
    else
      std::printf("{\"type\":\"scenario_loaded\",");
    std::printf("\"scenario_id\":\"%s\","
                "\"schema_version\":1,\"seed\":\"%llu\","
                "\"random_algorithm\":\"pcg32-xsh-rr-v1\","
                "\"random_draws\":%llu,\"input_digest\":\"%s\"}\n",
        scenario.scenario_id.c_str(),
        static_cast<unsigned long long>(scenario.seed),
        static_cast<unsigned long long>(scenario.random_draws),
        input_digest_text);
    observe(observer, session, scenario);
  }
  const std::uint64_t initialize_ns =
      elapsed_ns(phase_start, std::chrono::steady_clock::now());

  phase_start = std::chrono::steady_clock::now();
  std::uint64_t discovery_window_ns = 20U;
  if (config.identity_enabled) {
    const std::uint64_t max = std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t hop_count = std::min<std::uint64_t>(
        UINT8_MAX, static_cast<std::uint64_t>(options.devices - 1U));
    if (hop_count != 0U && config.network_latency_ns >
        max / (2U * hop_count))
      return fail(session, "identity discovery window overflows virtual time");
    discovery_window_ns = std::max(discovery_window_ns,
        2U * hop_count * config.network_latency_ns);
  }
  if (discovery_window_ns >
      std::numeric_limits<std::uint64_t>::max() - session.now_ns())
    return fail(session, "identity discovery deadline overflows virtual time");
  const std::uint64_t discovery_end = session.now_ns() + discovery_window_ns;
  const RuntimeSessionStatus discovery_status = advance_to(discovery_end);
  if (discovery_status != RuntimeSessionStatus::Ok) {
    std::fprintf(stderr, "identity/DES initialization failed status=%d at %llu ns\n",
        static_cast<int>(discovery_status),
        static_cast<unsigned long long>(session.now_ns()));
    return fail(session, "identity/DES initialization failed");
  }
  const std::uint64_t discovery_ns =
      elapsed_ns(phase_start, std::chrono::steady_clock::now());

  std::size_t discovered_peers = 0U;
  std::size_t providers_queried = 0U;
  std::vector<std::size_t> task_provider_devices;
  std::vector<std::uint32_t> task_capability_kinds(
      options.tasks, UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1);
  if (options.scenario.has_value()) {
    task_capability_kinds = options.scenario->task_capability_kinds;
    for (const std::uint32_t required : task_capability_kinds) {
      std::size_t selected = options.devices;
      for (std::size_t peer = 1U; peer < options.devices; ++peer) {
        const auto &device = config.device_configs[peer];
        if (device.temperature_provider_enabled &&
            device.environment_capability_kind == required &&
            options.scenario->device_initially_online[peer] != 0U) {
          selected = peer;
          break;
        }
      }
      if (selected == options.devices)
        return fail(session, "no online Provider matches a task capability");
      task_provider_devices.push_back(selected);
    }
  } else {
    if (options.executor.has_value()) {
      task_provider_devices.assign(options.tasks, *options.executor);
    } else {
      for (std::size_t peer = 1U; peer < options.devices; ++peer)
        if (task_provider_devices.size() < options.tasks)
          task_provider_devices.push_back(peer);
    }
  }
  std::vector<std::size_t> peers_to_query = task_provider_devices;
  std::sort(peers_to_query.begin(), peers_to_query.end());
  peers_to_query.erase(std::unique(peers_to_query.begin(), peers_to_query.end()),
                       peers_to_query.end());
  for (const std::size_t peer : peers_to_query) {
    std::uint64_t capability_request = 0U;
    std::uint64_t resource_request = 0U;
    if (session.remote_capability_query(0U, peer, 0U, &capability_request) != UIM_OK)
      return fail(session, "Capability query could not be queued");
    uim_core_remote_capability_response_v1_t capability{};
    uim_core_resource_response_v1_t resource{};
    uim_status_t capability_status = UIM_CORE_RUNTIME_ERR_EMPTY;
    uim_status_t resource_status = UIM_CORE_RUNTIME_ERR_EMPTY;
    const std::uint64_t hop_count = std::min<std::uint64_t>(
        UINT8_MAX, static_cast<std::uint64_t>(options.devices - 1U));
    const std::uint64_t route_window_ns = std::max<std::uint64_t>(
        UINT64_C(1000), 2U * hop_count * config.network_latency_ns);
    const std::uint64_t query_attempts = std::min<std::uint64_t>(
        UINT64_C(1000000), std::max<std::uint64_t>(100U,
            route_window_ns / UINT64_C(1000) + 1U));
    const auto advance_query = [&]() {
      if (advance_to(session.now_ns() + 1000U) != RuntimeSessionStatus::Ok)
        return false;
      TemperatureSample sample{};
      for (std::size_t device = 0U; device < options.devices; ++device)
        while (session.take_sample(device, &sample)) {}
      return true;
    };
    for (std::uint64_t attempt = 0U; attempt < query_attempts &&
         capability_status == UIM_CORE_RUNTIME_ERR_EMPTY; ++attempt) {
      capability_status =
          session.remote_capability_response_next(0U, &capability);
      if (capability_status != UIM_CORE_RUNTIME_ERR_EMPTY) break;
      if (!advance_query())
        return fail(session, "Capability discovery failed");
    }
    if (capability_status != UIM_OK ||
        capability.request_id != capability_request ||
        capability.status != UIM_CORE_REMOTE_CAPABILITY_STATUS_OK ||
        capability.capability_count == 0U) {
      std::fprintf(stderr,
          "peer=%zu cap_rc=%d cap_id=%llu/%llu cap_status=%u caps=%u "
          "accepted=%llu delivered=%llu\n",
          peer, capability_status,
          static_cast<unsigned long long>(capability.request_id),
          static_cast<unsigned long long>(capability_request),
          capability.status, capability.capability_count,
          static_cast<unsigned long long>(session.stats().network.frames_accepted),
          static_cast<unsigned long long>(session.stats().network.frames_delivered));
      return fail(session, "peer capability/resource evidence invalid");
    }
    if (session.resource_query(0U, peer, &resource_request) != UIM_OK)
      return fail(session, "resource query could not be queued");
    for (std::uint64_t attempt = 0U; attempt < query_attempts &&
         resource_status == UIM_CORE_RUNTIME_ERR_EMPTY; ++attempt) {
      resource_status = session.resource_response_next(0U, &resource);
      if (resource_status != UIM_CORE_RUNTIME_ERR_EMPTY) break;
      if (!advance_query())
        return fail(session, "resource discovery failed");
    }
    if (resource_status != UIM_OK || resource.request_id != resource_request ||
        resource.status != UIM_CORE_RESOURCE_STATUS_OK) {
      std::fprintf(stderr, "peer=%zu resource_rc=%d request=%llu/%llu status=%u\n",
          peer, resource_status,
          static_cast<unsigned long long>(resource.request_id),
          static_cast<unsigned long long>(resource_request), resource.status);
      return fail(session, "peer resource evidence invalid");
    }
    ++discovered_peers;
    ++providers_queried;
  }

  std::vector<uim_task_id_v1_t> task_ids(options.tasks);
  std::vector<std::uint64_t> remote_request_ids(options.tasks, 0U);
  std::vector<std::array<std::uint8_t,
      UIM_CORE_IDENTITY_DEVICE_ID_BYTES>> executor_ids(options.tasks);
  std::vector<std::uint64_t> task_started_at_ns(options.tasks, 0U);
  std::vector<std::uint64_t> task_virtual_observation_delays_ns;
  task_virtual_observation_delays_ns.reserve(options.tasks);
  std::uint64_t cached_capabilities = 0U;
  std::uint64_t cached_resources = 0U;
  if (options.tasks != 0U) {
    (void)session.remote_capability_cache_count(0U, &cached_capabilities);
    (void)session.resource_cache_count(0U, &cached_resources);
    if (cached_capabilities < peers_to_query.size() ||
        cached_resources < peers_to_query.size())
      return fail(session, "bounded discovery cache lacks eligible peers");
  }
  for (std::size_t index = 0U; index < options.tasks; ++index) {
    uim_task_descriptor_v1_t descriptor{};
    descriptor.struct_size = sizeof(descriptor);
    descriptor.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
    descriptor.task_kind = 1U; /* read-only environmental observation */
    descriptor.required_capability_kind = task_capability_kinds[index];
    descriptor.operation_kind =
        task_capability_kinds[index] ==
                UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1
            ? UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_PERCENT_V1
            : task_capability_kinds[index] ==
                    UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1
                ? UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_PASCAL_V1
                : UIM_CORE_REMOTE_CAPABILITY_OPERATION_READ_MILLI_C_V1;
    if (session.task_submit(0U, &descriptor, &task_ids[index]) != UIM_OK)
      return fail(session, "task submission failed");
  }

  phase_start = std::chrono::steady_clock::now();
  std::size_t assigned = 0U;
  std::size_t succeeded = 0U;
  std::size_t failed = 0U;
  std::size_t unknown = 0U;
  std::array<std::int64_t, 3U> measurement_sums{};
  std::array<std::size_t, 3U> measurement_counts{};
  std::uint64_t digest = UINT64_C(14695981039346656037);
  digest = hash_word(options.devices, digest);
  digest = hash_word(options.tasks, digest);
  digest = hash_word(static_cast<std::uint64_t>(config.topology), digest);
  const std::size_t task_batch = options.scenario.has_value()
      ? options.scenario->task_concurrency : 4U;
  const std::size_t kTaskBatch = task_batch;
  for (std::size_t batch = 0U; batch < task_ids.size(); batch += kTaskBatch) {
    const std::size_t batch_end =
        std::min(task_ids.size(), batch + kTaskBatch);
    for (std::size_t index = batch; index < batch_end; ++index) {
      uim_task_assignment_v1_t assignment{};
      assignment.struct_size = sizeof(assignment);
      assignment.abi_version = UIM_CORE_TASK_ABI_VERSION_1;
      const uim_status_t assignment_status = session.task_assign_remote(
          0U, &task_ids[index], &assignment);
      if (assignment_status != UIM_OK ||
          assignment.state != UIM_CORE_TASK_STATE_SUBMITTED) {
        std::fprintf(stderr, "assignment failed status=%d state=%u\n",
                     assignment_status, assignment.state);
        return fail(session, "no eligible remote executor for task");
      }
      std::memcpy(executor_ids[index].data(), assignment.device_id,
                  executor_ids[index].size());
      task_started_at_ns[index] = session.now_ns();
      remote_request_ids[index] = assignment.remote_request_id;
      ++assigned;
    }
    const std::uint64_t task_route_window_ns =
        2U * std::min<std::uint64_t>(UINT8_MAX,
            static_cast<std::uint64_t>(options.devices - 1U)) *
            config.network_latency_ns;
    /* Periodic Providers already drive their Host Poll cadence. Hosts without
       a periodic source are woken by message delivery through DES/HAL, so the
       much slower identity announcement interval is not a task wait. Using it
       here can exhaust the bounded DES event budget by generating irrelevant
       periodic samples while waiting for a result. */
    const std::uint64_t host_poll_window_ns = config.period_ns;
    if (host_poll_window_ns >
        std::numeric_limits<std::uint64_t>::max() - task_route_window_ns)
      return fail(session, "task observation window overflows virtual time");
    const std::uint64_t task_wait_ns = std::max<std::uint64_t>(
        UINT64_C(1000), task_route_window_ns + host_poll_window_ns);
    const std::uint64_t task_window_start_ns = session.now_ns();
    if (task_wait_ns > UINT64_MAX - task_window_start_ns)
      return fail(session, "task observation window overflows virtual time");
    const std::uint64_t task_window_end_ns = task_window_start_ns + task_wait_ns;
    std::uint64_t recovery_event_ns = UINT64_MAX;
    if (options.scenario.has_value()) {
      for (const auto &event : options.scenario->events) {
        if ((event.kind == ScenarioEventKind::LinkUp ||
             event.kind == ScenarioEventKind::DeviceOnline) &&
            event.time_ns > task_window_start_ns &&
            event.time_ns <= task_window_end_ns)
          recovery_event_ns = std::min(recovery_event_ns, event.time_ns);
      }
    }
    if (recovery_event_ns != UINT64_MAX) {
      if (advance_to(recovery_event_ns) != RuntimeSessionStatus::Ok)
        return fail(session, "network recovery event dispatch failed");
      for (std::size_t index = batch; index < batch_end; ++index) {
        std::uint32_t state = 0U;
        if (!read_task_state(session, task_ids[index], &state))
          return fail(session, "task state query failed at network recovery");
        if (state != UIM_CORE_TASK_STATE_SUBMITTED &&
            state != UIM_CORE_TASK_STATE_RUNNING)
          continue;
        const uim_status_t retry_status = session.remote_capability_retry(
            0U, remote_request_ids[index]);
        if (retry_status != UIM_OK &&
            retry_status != UIM_CORE_REMOTE_CAPABILITY_ERR_STALE_REFERENCE) {
          std::fprintf(stderr, "idempotent task retry status=%d request=%llu\n",
              retry_status,
              static_cast<unsigned long long>(remote_request_ids[index]));
          return fail(session, "remote task retry after recovery failed");
        }
      }
    }
    if (advance_to(task_window_end_ns) != RuntimeSessionStatus::Ok)
      return fail(session, "distributed task execution failed");
    for (std::size_t index = batch; index < batch_end; ++index) {
    std::uint32_t state = 0U;
    if (!read_task_state(session, task_ids[index], &state))
      return fail(session, "task state query failed");
    if (state == UIM_CORE_TASK_STATE_OUTCOME_UNKNOWN) {
      ++unknown;
      return fail(session, "task outcome remains UNKNOWN; retained safely");
    }
    std::uint64_t required = 0U;
    std::array<std::uint8_t, 4U> result{};
    const uim_status_t result_status = session.task_result_consume(
        0U, &task_ids[index], result.data(), result.size(), &required);
    if (result_status != UIM_OK) {
      std::fprintf(stderr, "task completion unavailable status=%d state=%u "
          "started_ns=%llu now_ns=%llu required=%llu frames=%llu/%llu pending=%zu\n", result_status, state,
          static_cast<unsigned long long>(task_started_at_ns[index]),
          static_cast<unsigned long long>(session.now_ns()),
          static_cast<unsigned long long>(required),
          static_cast<unsigned long long>(session.stats().network.frames_accepted),
          static_cast<unsigned long long>(session.stats().network.frames_delivered),
          session.stats().network.frames_pending);
      for (std::size_t device = 0U; device < options.devices; ++device) {
        RuntimeHostMetrics metrics{};
        if (session.device_metrics(device, &metrics))
          std::fprintf(stderr, "route[%zu]=%llu/%llu/%llu provider=%llu/%llu\n",
              device, static_cast<unsigned long long>(metrics.routing.pending_count),
              static_cast<unsigned long long>(metrics.routing.discovery_started),
              static_cast<unsigned long long>(metrics.routing.messages_delivered),
              static_cast<unsigned long long>(metrics.provider_requests),
              static_cast<unsigned long long>(metrics.provider_responses));
      }
      return fail(session, "task completion consume failed");
    }
    digest = hash_word(state, digest);
    for (const std::uint8_t byte : executor_ids[index])
      digest = hash_word(byte, digest);
    for (const std::uint64_t word : task_ids[index].opaque)
      digest = hash_word(word, digest);
    if (state == UIM_CORE_TASK_STATE_SUCCEEDED) {
      if (required != result.size())
        return fail(session, "successful task result has invalid size");
      const std::uint32_t milli_c =
          static_cast<std::uint32_t>(result[0]) |
          (static_cast<std::uint32_t>(result[1]) << 8U) |
          (static_cast<std::uint32_t>(result[2]) << 16U) |
          (static_cast<std::uint32_t>(result[3]) << 24U);
      const std::size_t measurement_index =
          static_cast<std::size_t>(task_capability_kinds[index] - 1U);
      if (measurement_index >= measurement_sums.size())
        return fail(session, "task returned an unsupported measurement kind");
      measurement_sums[measurement_index] += static_cast<std::int32_t>(milli_c);
      ++measurement_counts[measurement_index];
        const std::uint64_t virtual_observation_delay =
          session.now_ns() - task_started_at_ns[index];
        task_virtual_observation_delays_ns.push_back(virtual_observation_delay);
        digest = hash_word(virtual_observation_delay, digest);
      char executor_hex[UIM_CORE_IDENTITY_DEVICE_ID_BYTES * 2U + 1U]{};
      for (std::size_t byte = 0U; byte < executor_ids[index].size(); ++byte)
        std::snprintf(executor_hex + byte * 2U, 3U, "%02x",
                      executor_ids[index][byte]);
      const bool is_temperature = task_capability_kinds[index] ==
          UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
      if (observer)
        std::printf("{\"type\":\"event\",\"time_ns\":%llu,\"kind\":\"task_result\",",
                    static_cast<unsigned long long>(session.now_ns()));
      else
        std::printf("{\"type\":\"task_result\",");
      std::printf("\"task\":%zu,"
                  "\"executor_device_id\":\"%s\","
                  "\"capability\":\"%s\",\"value\":%d,\"unit\":\"%s\",",
                  index, executor_hex,
                  capability_name(task_capability_kinds[index]),
                  static_cast<std::int32_t>(milli_c),
                  measurement_unit(task_capability_kinds[index]));
      if (is_temperature)
        std::printf("\"temperature_millic\":%d,",
                    static_cast<std::int32_t>(milli_c));
      std::printf("\"virtual_observation_delay_ns\":%llu,"
                  "\"state\":\"succeeded\"}\n",
                  static_cast<unsigned long long>(virtual_observation_delay));
      digest = hash_word(milli_c, digest);
      ++succeeded;
    } else {
      ++failed;
    }
    const uim_status_t release_status = session.task_release(0U, &task_ids[index]);
    if (release_status != UIM_OK) {
      std::fprintf(stderr, "task release status=%d\n", release_status);
      return fail(session, "task release failed after terminal result");
    }
    }
  }
  if (options.scenario.has_value()) {
    const std::uint64_t scenario_end = config.initial_time_ns +
        options.scenario->duration_ns;
    if (session.now_ns() > scenario_end ||
        advance_to(scenario_end) != RuntimeSessionStatus::Ok)
      return fail(session, "scenario events or duration could not be completed");
  }
  const std::uint64_t task_wall_ns =
      elapsed_ns(phase_start, std::chrono::steady_clock::now());
  const RuntimeSessionResourceMetrics resources = session.resource_metrics();

  for (std::size_t device = 0U; device < options.devices; ++device) {
    TemperatureSample sample{};
    while (session.take_sample(device, &sample)) {}
  }
  const auto close_start = std::chrono::steady_clock::now();
  std::uint32_t remaining_event_batches = kStopDrainEventBatchLimit;
  std::uint32_t drain_batch_count = 0U;
  RuntimeSessionStatus drain_status = RuntimeSessionStatus::Ok;
  RuntimeSessionStatus stop_status = session.request_stop();
  for (std::uint32_t attempt = 0U;
       stop_status == RuntimeSessionStatus::Busy &&
       attempt < kStopDrainAttemptLimit; ++attempt) {
    TemperatureSample sample{};
    for (std::size_t device = 0U; device < options.devices; ++device)
      while (session.take_sample(device, &sample)) {}
    drain_status = advance_stop_drain(session, &remaining_event_batches,
                                      &drain_batch_count);
    if (drain_status != RuntimeSessionStatus::Ok)
      break;
    stop_status = session.request_stop();
  }
  RuntimeSessionStatus close_status = stop_status == RuntimeSessionStatus::Ok
      ? session.close() : RuntimeSessionStatus::Busy;
  for (std::uint32_t attempt = 0U;
       close_status == RuntimeSessionStatus::Busy && attempt < 1000U;
       ++attempt) {
    TemperatureSample sample{};
    for (std::size_t device = 0U; device < options.devices; ++device)
      while (session.take_sample(device, &sample)) {}
    close_status = session.close();
    if (close_status != RuntimeSessionStatus::Busy) break;
    drain_status = advance_stop_drain(session, &remaining_event_batches,
                                      &drain_batch_count);
    if (drain_status != RuntimeSessionStatus::Ok)
      break;
  }
  if (stop_status != RuntimeSessionStatus::Ok ||
      close_status != RuntimeSessionStatus::Ok) {
    const RuntimeSessionStats diagnostic = session.stats();
    std::fprintf(stderr,
        "shutdown_diagnostic stop_status=%d close_status=%d "
        "cores_created=%zu cores_started=%zu cores_stopped=%zu "
        "cores_closed=%zu frames_pending=%zu frames_accepted=%llu "
        "frames_delivered=%llu frames_dropped=%llu des_events_remaining=%zu "
        "des_current_time=%llu des_next_event_time=%s%llu "
        "drain_status=%d last_host_status=%d "
        "drain_batch_count=%u drain_budget_remaining=%u\n",
        static_cast<int>(stop_status), static_cast<int>(close_status),
        diagnostic.cores_created, diagnostic.cores_started,
        diagnostic.cores_stopped, diagnostic.cores_closed,
        diagnostic.network.frames_pending,
        static_cast<unsigned long long>(diagnostic.network.frames_accepted),
        static_cast<unsigned long long>(diagnostic.network.frames_delivered),
        static_cast<unsigned long long>(diagnostic.network.frames_dropped),
        diagnostic.des_events_remaining,
        static_cast<unsigned long long>(diagnostic.des_current_time_ns),
        diagnostic.des_next_event_available ? "" : "none/",
        static_cast<unsigned long long>(diagnostic.des_next_event_time_ns),
        static_cast<int>(drain_status),
        static_cast<int>(diagnostic.last_host_status), drain_batch_count,
        remaining_event_batches);
    std::size_t routing_pending = 0U;
    for (std::size_t device = 0U; device < options.devices; ++device) {
      RuntimeHostMetrics metrics{};
      if (session.device_metrics(device, &metrics))
        routing_pending += metrics.routing.pending_count;
      if (metrics.routing.pending_count != 0U)
        std::fprintf(stderr, "shutdown_routing_pending core=%zu count=%llu\n",
            device,
            static_cast<unsigned long long>(metrics.routing.pending_count));
    }
    std::fprintf(stderr, "shutdown_routing_pending_total=%zu\n",
                 routing_pending);
    return fail(session, "safe stop/drain/close failed",
                remaining_event_batches);
  }
  const std::uint64_t close_ns =
      elapsed_ns(close_start, std::chrono::steady_clock::now());
  const RuntimeSessionStats stats = session.stats();
  if (stats.cores_created != options.devices ||
      stats.cores_closed != options.devices ||
      (stats.network.frames_dropped != 0U && !options.scenario.has_value()) ||
      stats.network.frames_pending != 0U ||
      (options.devices > 1U && stats.network.frames_delivered != 0U &&
       !options.scenario.has_value() &&
       (stats.virtual_energy.tx_uj == 0U ||
        stats.virtual_energy.rx_uj == 0U))) {
    std::fprintf(stderr, "session invariant failed created=%zu closed=%zu dropped=%llu pending=%zu tx=%llu rx=%llu\n",
        stats.cores_created, stats.cores_closed,
        static_cast<unsigned long long>(stats.network.frames_dropped),
        stats.network.frames_pending,
        static_cast<unsigned long long>(stats.virtual_energy.tx_uj),
        static_cast<unsigned long long>(stats.virtual_energy.rx_uj));
    return 3;
  }
  digest = hash_word(stats.provider_requests, digest);
  digest = hash_word(stats.provider_responses, digest);
  digest = hash_word(stats.network.frames_dropped, digest);
  digest = hash_word(stats.network.frames_pending, digest);
  digest = hash_word(stats.network.frames_delivered, digest);
  if (options.scenario.has_value()) {
    digest = hash_word(scenario_input_digest, digest);
    digest = hash_word(scenario_event_digest, digest);
  }
  std::sort(task_virtual_observation_delays_ns.begin(),
            task_virtual_observation_delays_ns.end());
  const std::uint64_t observation_min =
      task_virtual_observation_delays_ns.empty()
          ? 0U : task_virtual_observation_delays_ns.front();
  const std::uint64_t observation_p50 =
      task_virtual_observation_delays_ns.empty()
          ? 0U : task_virtual_observation_delays_ns[
              (task_virtual_observation_delays_ns.size() - 1U) / 2U];
  const std::size_t p95_index = task_virtual_observation_delays_ns.empty()
      ? 0U : (95U * task_virtual_observation_delays_ns.size() + 99U) / 100U - 1U;
  const std::uint64_t observation_p95 =
      task_virtual_observation_delays_ns.empty()
          ? 0U : task_virtual_observation_delays_ns[p95_index];
  const std::uint64_t observation_max =
      task_virtual_observation_delays_ns.empty()
          ? 0U : task_virtual_observation_delays_ns.back();

  const std::uint64_t total_wall_ns =
      elapsed_ns(wall_start, std::chrono::steady_clock::now());
  if (options.scenario.has_value()) {
    char input_digest_text[17]{};
    char result_digest_text[17]{};
    std::snprintf(input_digest_text, sizeof(input_digest_text), "%016llx",
        static_cast<unsigned long long>(scenario_input_digest));
    std::snprintf(result_digest_text, sizeof(result_digest_text), "%016llx",
        static_cast<unsigned long long>(digest));
    if (observer)
      std::printf("{\"type\":\"event\",\"time_ns\":%llu,\"kind\":\"scenario_determinism\",",
                  static_cast<unsigned long long>(session.now_ns()));
    else
      std::printf("{\"type\":\"scenario_determinism\",");
    std::printf(""
                "\"input_digest\":\"%s\",\"result_digest\":\"%s\","
                "\"seed\":\"%llu\",\"random_draws\":%llu,"
                "\"events_applied\":%zu,"
                "\"wall_clock_and_rss_in_digest\":false}\n",
        input_digest_text, result_digest_text,
        static_cast<unsigned long long>(options.scenario->seed),
        static_cast<unsigned long long>(options.scenario->random_draws),
        next_scenario_event);
  }
  if (observer)
    std::printf("{\"type\":\"result\",\"time_ns\":%llu,\"kind\":\"session_summary\",",
                static_cast<unsigned long long>(session.now_ns()));
  else
    std::printf("{\"type\":\"session_summary\",");
  std::printf(
      "\"configured_cores\":%zu,"
      "\"cores_created\":%zu,\"cores_closed\":%zu,\"topology\":\"%s\","
      "\"discovered_peers\":%zu,\"providers_queried\":%zu,"
      "\"tasks_submitted\":%zu,\"tasks_assigned\":%zu,"
      "\"tasks_succeeded\":%zu,\"tasks_failed\":%zu,"
      "\"tasks_unknown\":%zu,\"temperature_samples_aggregated\":%zu,"
      "\"temperature_mean_millic\":%lld,"
      "\"humidity_samples_aggregated\":%zu,\"humidity_mean_milli_percent\":%lld,"
      "\"pressure_samples_aggregated\":%zu,\"pressure_mean_pa\":%lld,"
      "\"provider_requests\":%llu,"
      "\"provider_responses\":%llu,\"internal_completions\":%llu,"
      "\"external_completions\":%llu,\"events\":%llu,"
      "\"frames_accepted\":%llu,\"frames_delivered\":%llu,"
      "\"frames_dropped\":%llu,\"frames_pending\":%zu,"
      "\"task_virtual_observation_delay_ns\":{\"min\":%llu,\"p50\":%llu,"
      "\"p95\":%llu,\"max\":%llu,\"samples\":%zu},"
      "\"task_observation_semantics\":"
      "\"elapsed virtual time until the first result poll after a bounded "
      "route-scaled run window; upper bound, not exact completion timestamp\","
      "\"duplicate_task_submissions\":0,"
      "\"core_allocator_peak_sum_bytes\":%llu,"
      "\"resources\":{\"core_allocator_current_bytes\":%llu,"
      "\"core_allocator_peak_sum_bytes\":%llu,"
      "\"host_owned_storage_bytes\":%llu,"
      "\"des_owned_storage_bytes\":%llu,"
      "\"hal_owned_storage_bytes\":%llu,"
      "\"virtual_network_owned_storage_bytes\":%llu,"
      "\"other_owned_storage_bytes\":%llu,"
      "\"accounted_owned_storage_bytes\":%llu,"
      "\"storage_is_capacity_based\":%s,"
      "\"sample_phase\":\"after_simulation_before_shutdown_drain\","
      "\"process_peak_rss_bytes\":%llu},"
      "\"virtual_energy\":{\"tx_uj\":%llu,\"rx_uj\":%llu,"
      "\"compute_uj\":%llu,\"idle_uj\":%llu,"
      "\"sleep_uj\":%llu},"
      "\"virtual_energy_tx_uj\":%llu,\"virtual_energy_rx_uj\":%llu,"
      "\"virtual_energy_model\":\"configurable microjoule frame/service charges and microwatt idle/sleep rates; modeled, not measured hardware power\","
      "\"phase_wall_ns\":{\"initialize\":%llu,\"discovery\":%llu,"
      "\"task_execution\":%llu,\"shutdown\":%llu,\"total\":%llu},"
      "\"virtual_time_ns\":%llu,\"deterministic_digest\":\"%016llx\","
      "\"close\":\"ok\"}\n",
      options.devices, stats.cores_created, stats.cores_closed,
      topology_name(config.topology), discovered_peers, providers_queried,
      options.tasks, assigned, succeeded, failed, unknown,
      measurement_counts[0U],
      static_cast<long long>(measurement_counts[0U] == 0U ? 0 :
          measurement_sums[0U] /
              static_cast<std::int64_t>(measurement_counts[0U])),
      measurement_counts[1U],
      static_cast<long long>(measurement_counts[1U] == 0U ? 0 :
          measurement_sums[1U] /
              static_cast<std::int64_t>(measurement_counts[1U])),
      measurement_counts[2U],
      static_cast<long long>(measurement_counts[2U] == 0U ? 0 :
          measurement_sums[2U] /
              static_cast<std::int64_t>(measurement_counts[2U])),
      static_cast<unsigned long long>(stats.provider_requests),
      static_cast<unsigned long long>(stats.provider_responses),
      static_cast<unsigned long long>(stats.internal_completions_consumed),
      static_cast<unsigned long long>(stats.external_completions_consumed),
      static_cast<unsigned long long>(stats.events_dispatched),
      static_cast<unsigned long long>(stats.network.frames_accepted),
      static_cast<unsigned long long>(stats.network.frames_delivered),
      static_cast<unsigned long long>(stats.network.frames_dropped),
      stats.network.frames_pending,
      static_cast<unsigned long long>(observation_min),
      static_cast<unsigned long long>(observation_p50),
      static_cast<unsigned long long>(observation_p95),
      static_cast<unsigned long long>(observation_max),
      task_virtual_observation_delays_ns.size(),
      static_cast<unsigned long long>(resources.core_allocator_peak_sum_bytes),
      static_cast<unsigned long long>(resources.core_allocator_current_bytes),
      static_cast<unsigned long long>(resources.core_allocator_peak_sum_bytes),
      static_cast<unsigned long long>(resources.host_owned_storage_bytes),
      static_cast<unsigned long long>(resources.des_owned_storage_bytes),
      static_cast<unsigned long long>(resources.hal_owned_storage_bytes),
      static_cast<unsigned long long>(resources.virtual_network_owned_storage_bytes),
      static_cast<unsigned long long>(resources.other_owned_storage_bytes),
      static_cast<unsigned long long>(resources.accounted_owned_storage_bytes),
      resources.storage_is_capacity_based ? "true" : "false",
      static_cast<unsigned long long>(peak_rss_bytes()),
      static_cast<unsigned long long>(stats.virtual_energy.tx_uj),
      static_cast<unsigned long long>(stats.virtual_energy.rx_uj),
      static_cast<unsigned long long>(stats.virtual_energy.compute_uj),
      static_cast<unsigned long long>(stats.virtual_energy.idle_uj),
      static_cast<unsigned long long>(stats.virtual_energy.sleep_uj),
      static_cast<unsigned long long>(stats.virtual_energy.tx_uj),
      static_cast<unsigned long long>(stats.virtual_energy.rx_uj),
      static_cast<unsigned long long>(initialize_ns),
      static_cast<unsigned long long>(discovery_ns),
      static_cast<unsigned long long>(task_wall_ns),
      static_cast<unsigned long long>(close_ns),
      static_cast<unsigned long long>(total_wall_ns),
      static_cast<unsigned long long>(session.now_ns()),
      static_cast<unsigned long long>(digest));
  return failed == 0U && unknown == 0U && succeeded == options.tasks ? 0 : 4;
} catch (const Stopped &) {
  return 0;
}
