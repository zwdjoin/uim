#include "scenario_config.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace uim::simulator::apps {
namespace {
using json = nlohmann::json;
using uim::platforms::simulation::RuntimeDeviceConfig;
using uim::platforms::simulation::RuntimeSessionConfig;
using uim::platforms::simulation::RuntimeTopologyKind;

constexpr std::size_t kMaximumDevices = 100U;
constexpr std::size_t kMaximumTasks = 16U;
constexpr std::size_t kMaximumEvents = 10000U;
constexpr std::size_t kMaximumFileBytes = 4U * 1024U * 1024U;
constexpr std::uint64_t kMaximumRunEvents = UINT64_C(1000000);

void require(bool condition, const std::string &message) {
  if (!condition) throw std::runtime_error(message);
}

void require_object(const json &value, const std::string &where) {
  require(value.is_object(), where + " must be an object");
}

void require_keys(const json &value, const std::string &where,
                  const std::set<std::string> &required,
                  const std::set<std::string> &optional = {}) {
  require_object(value, where);
  for (const auto &key : required)
    require(value.contains(key), where + " is missing '" + key + "'");
  for (auto it = value.begin(); it != value.end(); ++it)
    require(required.count(it.key()) != 0U || optional.count(it.key()) != 0U,
            where + " has unknown field '" + it.key() + "'");
}

std::uint64_t unsigned_value(const json &value, const std::string &where,
                             std::uint64_t minimum,
                             std::uint64_t maximum) {
  require(value.is_number_unsigned() || value.is_number_integer(),
          where + " must be an integer");
  if (value.is_number_integer() && !value.is_number_unsigned())
    require(value.get<std::int64_t>() >= 0, where + " must be nonnegative");
  const std::uint64_t result = value.get<std::uint64_t>();
  require(result >= minimum && result <= maximum,
          where + " is outside its allowed range");
  return result;
}

std::int32_t int32_value(const json &value, const std::string &where,
                         std::int32_t minimum, std::int32_t maximum) {
  require(value.is_number_integer(), where + " must be an integer");
  std::int64_t result = 0;
  if (value.is_number_unsigned()) {
    const std::uint64_t unsigned_result = value.get<std::uint64_t>();
    require(unsigned_result <= static_cast<std::uint64_t>(maximum),
            where + " is outside its allowed range");
    result = static_cast<std::int64_t>(unsigned_result);
  } else {
    result = value.get<std::int64_t>();
  }
  require(result >= minimum && result <= maximum,
          where + " is outside its allowed range");
  return static_cast<std::int32_t>(result);
}

std::string string_value(const json &value, const std::string &where,
                         std::size_t maximum_length = 128U) {
  require(value.is_string(), where + " must be a string");
  std::string result = value.get<std::string>();
  require(!result.empty() && result.size() <= maximum_length,
          where + " has invalid length");
  return result;
}

std::uint64_t decimal_seed(const json &value) {
  const std::string text = string_value(value, "random.seed", 20U);
  std::uint64_t result = 0U;
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(),
                                      result, 10);
  require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size(),
          "random.seed must be an unsigned decimal string");
  return result;
}

class Pcg32 {
public:
  explicit Pcg32(std::uint64_t seed) noexcept {
    state_ = 0U;
    increment_ = ((seed ^ UINT64_C(0xda3e39cb94b95bdb)) << 1U) | 1U;
    (void)next();
    state_ += seed;
    (void)next();
  }

  std::uint32_t bounded(std::uint32_t bound,
                        std::uint64_t *draws) noexcept {
    const std::uint32_t threshold = static_cast<std::uint32_t>(-bound) % bound;
    for (;;) {
      const std::uint32_t value = next();
      if (draws != nullptr) ++*draws;
      if (value >= threshold) return value % bound;
    }
  }

private:
  std::uint32_t next() noexcept {
    const std::uint64_t old_state = state_;
    state_ = old_state * UINT64_C(6364136223846793005) + increment_;
    const std::uint32_t shifted = static_cast<std::uint32_t>(
        ((old_state >> 18U) ^ old_state) >> 27U);
    const std::uint32_t rotation = static_cast<std::uint32_t>(old_state >> 59U);
    return (shifted >> rotation) | (shifted << ((0U - rotation) & 31U));
  }

  std::uint64_t state_ = 0U;
  std::uint64_t increment_ = 1U;
};

RuntimeTopologyKind topology_value(const std::string &value) {
  if (value == "full") return RuntimeTopologyKind::FullMesh;
  if (value == "chain") return RuntimeTopologyKind::Chain;
  if (value == "ring") return RuntimeTopologyKind::Ring;
  if (value == "grid") return RuntimeTopologyKind::Grid;
  if (value == "star") return RuntimeTopologyKind::Star;
  if (value == "explicit") return RuntimeTopologyKind::Explicit;
  throw std::runtime_error("network.topology is not supported");
}

ScenarioEvent parse_event(const json &value, std::size_t index,
                          std::size_t device_count,
                          std::uint64_t start_ns,
                          std::uint64_t end_ns) {
  require_object(value, "events[" + std::to_string(index) + "]");
  require(value.contains("kind"), "events entry is missing 'kind'");
  const std::string kind = string_value(value.at("kind"), "events.kind");
  ScenarioEvent event{};
  event.input_sequence = index;
  event.time_ns = unsigned_value(value.value("time_ns", json{}),
      "events.time_ns", start_ns, end_ns);
  if (kind == "link_down" || kind == "link_up") {
    require_keys(value, "events[" + std::to_string(index) + "]",
                 {"kind", "time_ns", "first_device", "second_device"});
    event.kind = kind == "link_down" ? ScenarioEventKind::LinkDown
                                     : ScenarioEventKind::LinkUp;
    event.first = static_cast<std::size_t>(unsigned_value(
        value.at("first_device"), "events.first_device", 0U,
        device_count - 1U));
    event.second = static_cast<std::size_t>(unsigned_value(
        value.at("second_device"), "events.second_device", 0U,
        device_count - 1U));
    require(event.first != event.second,
            "link event endpoints must be different");
  } else if (kind == "device_offline" || kind == "device_online") {
    require_keys(value, "events[" + std::to_string(index) + "]",
                 {"kind", "time_ns", "device"});
    event.kind = kind == "device_offline" ? ScenarioEventKind::DeviceOffline
                                          : ScenarioEventKind::DeviceOnline;
    event.first = static_cast<std::size_t>(unsigned_value(
        value.at("device"), "events.device", 0U, device_count - 1U));
  } else if (kind == "sleep") {
    require_keys(value, "events[" + std::to_string(index) + "]",
                 {"kind", "time_ns", "device", "duration_ns"});
    event.kind = ScenarioEventKind::DeviceSleep;
    event.first = static_cast<std::size_t>(unsigned_value(
        value.at("device"), "events.device", 0U, device_count - 1U));
    event.duration_ns = unsigned_value(value.at("duration_ns"),
        "events.duration_ns", 1U, end_ns - event.time_ns);
  } else {
    throw std::runtime_error("events.kind is not supported");
  }
  return event;
}

ScenarioConfig decode(const json &root) {
  require_keys(root, "scenario",
      {"schema_version", "scenario_id", "random", "simulation",
       "devices", "network", "workload", "events", "energy"});
  require(unsigned_value(root.at("schema_version"), "schema_version", 1U, 1U)
              == 1U,
          "unsupported scenario schema_version");

  ScenarioConfig result{};
  result.scenario_id = string_value(root.at("scenario_id"), "scenario_id");
  require(std::all_of(result.scenario_id.begin(), result.scenario_id.end(),
      [](unsigned char value) {
        return (value >= 'a' && value <= 'z') ||
               (value >= 'A' && value <= 'Z') ||
               (value >= '0' && value <= '9') || value == '-' ||
               value == '_' || value == '.';
      }), "scenario_id may contain only ASCII letters, digits, '.', '_' and '-'");
  result.canonical_json = root.dump();
  require_keys(root.at("random"), "random", {"algorithm", "seed"});
  require(string_value(root.at("random").at("algorithm"),
                       "random.algorithm") == "pcg32-xsh-rr-v1",
          "unsupported random algorithm version");
  result.seed = decimal_seed(root.at("random").at("seed"));
  Pcg32 rng(result.seed);

  const json &simulation = root.at("simulation");
  require_keys(simulation, "simulation",
      {"duration_ns", "period_ns"},
      {"initial_time_ns", "time_domain_id", "epoch_id",
       "max_events_per_run"});
  RuntimeSessionConfig &session = result.session;
  session.initial_time_ns = unsigned_value(
      simulation.value("initial_time_ns", json(0U)),
      "simulation.initial_time_ns", 0U,
      std::numeric_limits<std::uint64_t>::max());
  result.duration_ns = unsigned_value(simulation.at("duration_ns"),
      "simulation.duration_ns", 1U,
      std::numeric_limits<std::uint64_t>::max());
  require(result.duration_ns <=
              std::numeric_limits<std::uint64_t>::max() - session.initial_time_ns,
          "simulation end time overflows uint64");
  require(result.duration_ns >= 20U,
          "simulation.duration_ns must cover the 20 ns discovery phase");
  const std::uint64_t end_ns = session.initial_time_ns + result.duration_ns;
  session.period_ns = unsigned_value(simulation.at("period_ns"),
      "simulation.period_ns", 1U,
      std::numeric_limits<std::uint64_t>::max() - session.initial_time_ns);
  session.time_domain_id = unsigned_value(
      simulation.value("time_domain_id", json(1U)),
      "simulation.time_domain_id", 1U,
      std::numeric_limits<std::uint64_t>::max());
  session.epoch_id = unsigned_value(simulation.value("epoch_id", json(1U)),
      "simulation.epoch_id", 1U, std::numeric_limits<std::uint64_t>::max());
  session.max_events_per_run = unsigned_value(
      simulation.value("max_events_per_run", json(kMaximumRunEvents)),
      "simulation.max_events_per_run", 1U, kMaximumRunEvents);

  const json &devices = root.at("devices");
  require(devices.is_array() && !devices.empty() &&
              devices.size() <= kMaximumDevices,
          "devices must contain 1..100 entries");
  session.device_count = devices.size();
  session.device_configs.reserve(devices.size());
  result.device_ids.reserve(devices.size());
  std::set<std::string> ids;
  Pcg32 values_rng(result.seed);
  for (std::size_t i = 0U; i < devices.size(); ++i) {
    const json &device = devices[i];
    require_keys(device, "devices[" + std::to_string(i) + "]",
        {"id", "type", "capabilities", "resources", "initial_state"},
        {"initial_temperature_millic", "temperature_step_millic",
         "temperature_noise_millic", "initial_humidity_milli_percent",
         "humidity_step_milli_percent", "initial_pressure_pa",
         "pressure_step_pa", "initial_reading", "reading_step"});
    const std::string id = string_value(device.at("id"), "devices.id");
    require(ids.insert(id).second, "device IDs must be unique");
    result.device_ids.push_back(id);
    const std::string type = string_value(device.at("type"), "devices.type");
    require(type == "core" || type == "temperature_sensor" ||
                type == "humidity_sensor" || type == "pressure_sensor" ||
                type == "environment_sensor",
            "devices.type must be core or a supported environment sensor");
    const json &capabilities = device.at("capabilities");
    require(capabilities.is_array(), "devices.capabilities must be an array");
    std::uint32_t environment_kind = 0U;
    if (type != "core") {
      require(capabilities.size() == 1U && capabilities[0].is_string(),
              "environment sensor must declare exactly one implemented capability");
      const std::string cap = capabilities[0].get<std::string>();
      if (cap == "temperature.v1")
        environment_kind = UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
      else if (cap == "humidity.v1")
        environment_kind = UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1;
      else if (cap == "pressure.v1")
        environment_kind = UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1;
      else
        require(false, "environment sensor declares an unsupported capability");
      require(type == "environment_sensor" ||
                  (type == "temperature_sensor" && environment_kind ==
                       UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1) ||
                  (type == "humidity_sensor" && environment_kind ==
                       UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1) ||
                  (type == "pressure_sensor" && environment_kind ==
                       UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1),
              "sensor type and declared capability do not match");
      result.environment_provider_devices.push_back(i);
      if (environment_kind == UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1)
        result.temperature_provider_devices.push_back(i);
    } else {
      require(capabilities.empty(),
              "core-only devices cannot declare capabilities");
    }
    const std::string state = string_value(device.at("initial_state"),
                                           "devices.initial_state");
    require(state == "online" || state == "offline",
            "devices.initial_state must be online or offline");
    result.device_initially_online.push_back(
        static_cast<unsigned char>(state == "online" ? 1U : 0U));
    require_keys(device.at("resources"), "devices.resources",
                 {}, {"allocator_budget_bytes", "task_capacity"});
    const json &resources = device.at("resources");
    RuntimeDeviceConfig per_device{};
    per_device.temperature_provider_enabled = type != "core";
    if (environment_kind != 0U)
      per_device.environment_capability_kind = environment_kind;
    per_device.allocator_budget_bytes = unsigned_value(
        resources.value("allocator_budget_bytes", json(UINT64_C(1048576))),
        "devices.resources.allocator_budget_bytes", 1U,
        UINT64_C(1) << 30U);
    per_device.task_capacity = unsigned_value(
        resources.value("task_capacity", json(16U)),
        "devices.resources.task_capacity", 1U, 4096U);
    const char *initial_name = "initial_temperature_millic";
    const char *step_name = "temperature_step_millic";
    std::int32_t initial_default = 20000;
    std::int32_t step_default = 250;
    if (environment_kind == UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1) {
      initial_name = "initial_humidity_milli_percent";
      step_name = "humidity_step_milli_percent";
      initial_default = 50000;
      step_default = 0;
    } else if (environment_kind == UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1) {
      initial_name = "initial_pressure_pa";
      step_name = "pressure_step_pa";
      initial_default = 101325;
      step_default = 0;
    }
    const std::int32_t initial = int32_value(
        device.value(initial_name, device.value("initial_reading", json(initial_default))),
        std::string("devices.") + initial_name, INT32_MIN, INT32_MAX);
    per_device.step_milli_celsius = int32_value(
        device.value(step_name, device.value("reading_step", json(step_default))),
        std::string("devices.") + step_name, INT32_MIN, INT32_MAX);
    const std::uint64_t noise = unsigned_value(
        device.value("temperature_noise_millic", json(0U)),
        "devices.temperature_noise_millic", 0U, 100000U);
    per_device.initial_milli_celsius = initial;
    if (noise != 0U) {
      const std::uint32_t span = static_cast<std::uint32_t>(noise * 2U + 1U);
      const std::int64_t adjusted = static_cast<std::int64_t>(initial) +
          static_cast<std::int64_t>(values_rng.bounded(
              span, &result.random_draws)) -
          static_cast<std::int64_t>(noise);
      require(adjusted >= INT32_MIN && adjusted <= INT32_MAX,
              "randomized initial reading is outside the int32 range");
      per_device.initial_milli_celsius = static_cast<std::int32_t>(adjusted);
    }
    session.device_configs.push_back(per_device);
    if (i == 0U) {
      session.allocator_budget_bytes = per_device.allocator_budget_bytes;
      session.task_capacity_per_device = per_device.task_capacity;
    }
  }
  const json &network = root.at("network");
  require_keys(network, "network", {"topology", "latency_ns"},
      {"grid_columns", "links", "packet_capacity", "drop_every_n",
       "duplicate_every_n", "reorder_delay_ns"});
  session.topology = topology_value(
      string_value(network.at("topology"), "network.topology"));
  session.network_enabled = session.device_count > 1U;
  session.identity_enabled = session.device_count > 1U;
  session.routing_enabled = session.device_count > 1U;
  session.remote_capability_enabled = session.device_count > 1U;
  session.resource_management_enabled = session.device_count > 1U;
  session.task_management_enabled = session.device_count > 1U;
  session.identity_hello_interval_ns = session.device_count <= 3U
      ? 10U : UINT64_C(1000000);
  session.identity_neighbor_lease_ns = UINT64_C(5000000);
  session.network_latency_ns = unsigned_value(network.at("latency_ns"),
      "network.latency_ns", 1U, std::numeric_limits<std::uint64_t>::max());
  const std::uint64_t default_packets = session.topology ==
          RuntimeTopologyKind::FullMesh
      ? static_cast<std::uint64_t>(session.device_count) *
            static_cast<std::uint64_t>(session.device_count + 1U)
      : std::max<std::uint64_t>(256U,
            static_cast<std::uint64_t>(session.device_count) * 4U);
  session.network_packet_capacity = static_cast<std::size_t>(unsigned_value(
      network.value("packet_capacity", json(default_packets)),
      "network.packet_capacity", 1U, 1000000U));
  session.network_drop_every_n = unsigned_value(
      network.value("drop_every_n", json(0U)), "network.drop_every_n", 0U,
      std::numeric_limits<std::uint64_t>::max());
  session.network_duplicate_every_n = unsigned_value(
      network.value("duplicate_every_n", json(0U)),
      "network.duplicate_every_n", 0U,
      std::numeric_limits<std::uint64_t>::max());
  session.network_reorder_delay_ns = unsigned_value(
      network.value("reorder_delay_ns", json(0U)),
      "network.reorder_delay_ns", 0U,
      std::numeric_limits<std::uint64_t>::max());
  session.route_max_hops = std::min<std::uint64_t>(
      UINT8_MAX, static_cast<std::uint64_t>(session.device_count - 1U));
  if (network.contains("grid_columns"))
    session.grid_columns = static_cast<std::size_t>(unsigned_value(
        network.at("grid_columns"), "network.grid_columns", 1U,
        session.device_count));
  if (network.contains("links")) {
    const json &links = network.at("links");
    require(links.is_array() && links.size() <=
        session.device_count * (session.device_count - 1U) / 2U,
        "network.links exceeds the topology capacity");
    session.topology_links.reserve(links.size());
    std::set<std::pair<std::size_t, std::size_t>> unique_links;
    for (const json &link : links) {
      require(link.is_array() && link.size() == 2U,
              "each network link must be a two-element array");
      const auto first = static_cast<std::size_t>(unsigned_value(
          link[0], "network.links[].first", 0U, session.device_count - 1U));
      const auto second = static_cast<std::size_t>(unsigned_value(
          link[1], "network.links[].second", 0U, session.device_count - 1U));
      require(first != second, "network links cannot connect a device to itself");
      const auto edge = std::minmax(first, second);
      require(unique_links.insert(edge).second, "network.links contains a duplicate");
      session.topology_links.emplace_back(first, second);
    }
  }
  if (session.topology == RuntimeTopologyKind::Explicit)
    require(network.contains("links"), "explicit topology requires network.links");
  else
    require(!network.contains("links"),
            "network.links is only valid with explicit topology");
  if (session.topology != RuntimeTopologyKind::Grid)
    require(!network.contains("grid_columns"),
            "network.grid_columns is only valid with grid topology");

  std::uint64_t route_round_trip_window_ns = 0U;
  std::uint64_t discovery_window_ns = 20U;
  if (session.identity_enabled) {
    const std::uint64_t maximum =
        std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t hop_count = session.route_max_hops;
    require(hop_count == 0U || session.network_latency_ns <=
                maximum / (2U * hop_count),
            "network discovery window exceeds the uint64 time range");
    route_round_trip_window_ns =
        2U * hop_count * session.network_latency_ns;
    discovery_window_ns = std::max(discovery_window_ns,
        route_round_trip_window_ns);
  }
  require(result.duration_ns >= discovery_window_ns,
          "simulation.duration_ns is too short for identity discovery");

  const json &workload = root.at("workload");
  require_keys(workload, "workload", {"type", "task_count", "concurrency"},
               {"capabilities"});
  const std::string workload_type =
      string_value(workload.at("type"), "workload.type");
  require(workload_type == "remote_temperature_read_v1" ||
              workload_type == "remote_environment_read_v1",
          "workload.type is not supported in scenario schema v1");
  result.task_count = static_cast<std::size_t>(unsigned_value(
      workload.at("task_count"), "workload.task_count", 0U, kMaximumTasks));
  result.task_concurrency = static_cast<std::size_t>(unsigned_value(
      workload.at("concurrency"), "workload.concurrency", 1U, 4U));
  result.task_capability_kinds.assign(result.task_count,
      UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1);
  if (workload.contains("capabilities")) {
    const json &requirements = workload.at("capabilities");
    require(workload_type == "remote_environment_read_v1" &&
                requirements.is_array() &&
                requirements.size() == result.task_count,
            "workload.capabilities must provide one capability per task");
    for (std::size_t i = 0U; i < requirements.size(); ++i) {
      require(requirements[i].is_string(),
              "workload.capabilities entries must be strings");
      const std::string capability = requirements[i].get<std::string>();
      if (capability == "temperature.v1")
        result.task_capability_kinds[i] =
            UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1;
      else if (capability == "humidity.v1")
        result.task_capability_kinds[i] =
            UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1;
      else if (capability == "pressure.v1")
        result.task_capability_kinds[i] =
            UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1;
      else
        require(false, "workload requests an unsupported capability");
    }
  }
  for (const std::uint32_t required : result.task_capability_kinds)
    require(std::any_of(session.device_configs.begin() +
                            (session.device_configs.empty() ? 0 : 1),
                        session.device_configs.end(),
                        [required](const RuntimeDeviceConfig &device) {
                          return device.temperature_provider_enabled &&
                              device.environment_capability_kind == required;
                        }),
            "workload capability has no registered remote Provider");
  require(result.task_count == 0U || result.task_count <=
              session.device_configs[0].task_capacity,
          "task_count exceeds the caller Core task capacity");
  require(result.task_count == 0U || session.device_count > 1U,
          "remote tasks require at least two Core devices");
  const std::uint64_t required_task_windows = result.task_count == 0U ? 0U :
      (result.task_count + result.task_concurrency - 1U) /
          result.task_concurrency;
  require(result.task_count <= std::numeric_limits<std::uint64_t>::max() / 2U,
          "provider query window count exceeds the uint64 time range");
  const std::uint64_t required_provider_query_windows =
      2U * static_cast<std::uint64_t>(result.task_count);
  const std::uint64_t route_window_ns = std::max<std::uint64_t>(
      UINT64_C(1000), route_round_trip_window_ns);
  const std::uint64_t host_poll_window_ns = std::max(
      session.period_ns, session.identity_hello_interval_ns);
  require(host_poll_window_ns <=
              std::numeric_limits<std::uint64_t>::max() - route_window_ns,
          "task wake window exceeds the uint64 time range");
  const std::uint64_t task_window_ns = std::max<std::uint64_t>(
      UINT64_C(1000), route_window_ns + host_poll_window_ns);
  require(required_provider_query_windows == 0U || route_window_ns <=
              std::numeric_limits<std::uint64_t>::max() /
                  required_provider_query_windows,
          "provider query windows exceed the uint64 time range");
  require(required_task_windows == 0U || task_window_ns <=
              (std::numeric_limits<std::uint64_t>::max() -
               required_provider_query_windows * route_window_ns) /
                  required_task_windows,
          "task execution windows exceed the uint64 time range");
  const std::uint64_t required_total_workload_ns =
      required_provider_query_windows * route_window_ns +
      required_task_windows * task_window_ns;
  session.remote_capability_timeout_ns = UINT64_C(1000000000);
  require(required_total_workload_ns <=
              result.duration_ns - discovery_window_ns,
          "simulation.duration_ns is too short for the configured task workload");
  if (result.task_count != 0U) {
    require(result.device_initially_online[0] != 0U,
            "the task caller Core must start online");
    for (const std::uint32_t required : result.task_capability_kinds) {
      const bool available = std::any_of(
          session.device_configs.begin() + 1, session.device_configs.end(),
          [&, required](const RuntimeDeviceConfig &device) {
            const std::size_t index = static_cast<std::size_t>(
                &device - session.device_configs.data());
            return device.temperature_provider_enabled &&
                device.environment_capability_kind == required &&
                result.device_initially_online[index] != 0U;
          });
      require(available,
              "task requirement has no initially online remote Provider");
    }
  }
  if (session.device_count == 1U)
    require(result.device_initially_online[0] != 0U,
            "single-Core scenarios cannot start network-offline");

  session.route_lease_ns = UINT64_C(1000000000);
  session.route_pending_timeout_ns = UINT64_C(1000000000);
  session.resource_cache_ttl_ns = UINT64_C(1000000000);
  session.resource_request_timeout_ns = UINT64_C(1000000000);
  session.resource_cache_capacity_per_device = std::max<std::size_t>(
      16U, std::min<std::size_t>(100U, session.device_count));
  session.resource_response_capacity_per_device = 8U;
  session.resource_max_in_flight_per_device = 4U;
  session.task_max_description_bytes = 1U;
  session.remote_capability_grants.reserve(
      result.environment_provider_devices.size());
  session.resource_query_grants.reserve(session.device_count - 1U);
  for (const std::size_t provider : result.environment_provider_devices) {
    if (provider == 0U) continue;
    session.remote_capability_grants.emplace_back(0U, provider);
    session.resource_query_grants.emplace_back(0U, provider);
  }

  const json &energy = root.at("energy");
  require_keys(energy, "energy", {},
      {"tx_uj_per_frame", "rx_uj_per_delivered_frame",
       "compute_uj_per_host_service", "idle_power_uw", "sleep_power_uw"});
  auto energy_value = [&energy](const char *name) {
    return energy.contains(name) ? unsigned_value(energy.at(name),
        std::string("energy.") + name, 0U,
        std::numeric_limits<std::uint64_t>::max()) : 0U;
  };
  session.virtual_energy.tx_uj_per_frame = energy_value("tx_uj_per_frame");
  session.virtual_energy.rx_uj_per_delivered_frame =
      energy_value("rx_uj_per_delivered_frame");
  session.virtual_energy.compute_uj_per_host_service =
      energy_value("compute_uj_per_host_service");
  session.virtual_energy.idle_power_uw = energy_value("idle_power_uw");
  session.virtual_energy.sleep_power_uw = energy_value("sleep_power_uw");

  const json &events = root.at("events");
  require(events.is_array() && events.size() <= kMaximumEvents,
          "events must be an array with at most 10000 entries");
  result.events.reserve(events.size());
  std::uint64_t prior_time = session.initial_time_ns;
  for (std::size_t i = 0U; i < events.size(); ++i) {
    ScenarioEvent event = parse_event(events[i], i, session.device_count,
                                      session.initial_time_ns, end_ns);
    require(event.time_ns >= prior_time,
            "events must be ordered by nondecreasing time; array order breaks ties");
    prior_time = event.time_ns;
    result.events.push_back(event);
  }
  require(session.device_count > 1U || result.events.empty(),
          "network and device lifecycle events require at least two Cores");

  return result;
}
} // namespace

bool parse_scenario_json(std::string_view text, ScenarioConfig *out,
                         std::string *error) noexcept {
  if (out == nullptr || error == nullptr || text.empty() ||
      text.size() > kMaximumFileBytes) {
    if (error != nullptr) *error = "invalid input or JSON exceeds 4 MiB";
    return false;
  }
  try {
    const json root = json::parse(text.begin(), text.end());
    ScenarioConfig parsed = decode(root);
    *out = std::move(parsed);
    error->clear();
    return true;
  } catch (const std::exception &exception) {
    *error = exception.what();
    return false;
  } catch (...) {
    *error = "unknown scenario parsing failure";
    return false;
  }
}

bool load_scenario_file(const std::string &path, ScenarioConfig *out,
                        std::string *error) noexcept {
  if (out == nullptr || error == nullptr || path.empty()) {
    if (error != nullptr) *error = "invalid path or output";
    return false;
  }
  try {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
      *error = "cannot open scenario file";
      return false;
    }
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    if (size <= 0 || static_cast<std::uint64_t>(size) > kMaximumFileBytes) {
      *error = "scenario file is empty or exceeds 4 MiB";
      return false;
    }
    input.seekg(0, std::ios::beg);
    std::string text(static_cast<std::size_t>(size), '\0');
    if (!input.read(text.data(), size)) {
      *error = "cannot read complete scenario file";
      return false;
    }
    return parse_scenario_json(text, out, error);
  } catch (const std::exception &exception) {
    *error = exception.what();
    return false;
  } catch (...) {
    *error = "unknown scenario file error";
    return false;
  }
}

} // namespace uim::simulator::apps
