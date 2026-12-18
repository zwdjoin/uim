#include "scenario_config.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {
int failures = 0;

void check(bool condition, const char *message) {
  if (condition) return;
  std::fprintf(stderr, "FAIL: %s\n", message);
  ++failures;
}
} // namespace

int main() {
  using uim::simulator::apps::ScenarioConfig;
  using uim::simulator::apps::load_scenario_file;
  using uim::simulator::apps::parse_scenario_json;

  ScenarioConfig first{};
  ScenarioConfig repeat{};
  ScenarioConfig rejected{};
  std::string error;
  const std::string path = UIM_TEST_SCENARIO_PATH;
  check(load_scenario_file(path, &first, &error),
        "versioned sample scenario should load");
  check(load_scenario_file(path, &repeat, &error),
        "same scenario should load repeatedly");
  check(first.scenario_id == "three-device-chain-temperature-v1",
        "scenario ID should be retained");
  check(first.session.device_count == 3U && first.task_count == 1U,
        "device and workload counts should be decoded");
  check(first.session.device_configs.size() == 3U,
        "per-Core resource and Provider settings should be retained");
  check(!first.session.device_configs[1].temperature_provider_enabled,
        "Core-only relay must not advertise a temperature Provider");
  check(first.temperature_provider_devices.size() == 2U,
        "only actual temperature Provider devices should be selectable");
  check(first.events.size() == 2U &&
            first.events[0].time_ns < first.events[1].time_ns,
        "scenario event order and virtual timestamps should be retained");
  check(first.random_draws == 1U &&
            first.session.device_configs[2].initial_milli_celsius ==
                repeat.session.device_configs[2].initial_milli_celsius,
        "PCG32 seed should reproduce configured temperature variation");
  check(first.canonical_json == repeat.canonical_json,
        "canonical scenario representation should be stable");

  ScenarioConfig heterogeneous{};
  check(load_scenario_file(UIM_TEST_HETEROGENEOUS_SCENARIO_PATH,
                           &heterogeneous, &error),
        "heterogeneous temperature/humidity/pressure scenario should load");
  check(heterogeneous.task_count == 3U &&
            heterogeneous.task_capability_kinds.size() == 3U &&
            heterogeneous.task_capability_kinds[0] ==
                UIM_CORE_REMOTE_CAPABILITY_KIND_TEMPERATURE_SENSOR_V1 &&
            heterogeneous.task_capability_kinds[1] ==
                UIM_CORE_REMOTE_CAPABILITY_KIND_HUMIDITY_SENSOR_V1 &&
            heterogeneous.task_capability_kinds[2] ==
                UIM_CORE_REMOTE_CAPABILITY_KIND_PRESSURE_SENSOR_V1,
        "each heterogeneous task should retain its required Capability kind");
  check(heterogeneous.environment_provider_devices.size() == 3U &&
            heterogeneous.session.device_configs[2].initial_milli_celsius ==
                48500 &&
            heterogeneous.session.device_configs[3].initial_milli_celsius ==
                100850,
        "sensor readings should come from per-device registered Provider config");
  std::ifstream heterogeneous_input(UIM_TEST_HETEROGENEOUS_SCENARIO_PATH,
                                    std::ios::binary);
  std::string heterogeneous_source(
      (std::istreambuf_iterator<char>(heterogeneous_input)),
      std::istreambuf_iterator<char>());
  const auto humidity_type = heterogeneous_source.find("humidity_sensor");
  if (humidity_type != std::string::npos)
    heterogeneous_source.replace(humidity_type,
        std::string("humidity_sensor").size(), "core");
  const std::string humidity_device_cap =
      "\"capabilities\": [\"humidity.v1\"]";
  const auto humidity_cap = heterogeneous_source.find(humidity_device_cap);
  if (humidity_cap != std::string::npos)
    heterogeneous_source.replace(humidity_cap, humidity_device_cap.size(),
                                  "\"capabilities\": []");
  check(!parse_scenario_json(heterogeneous_source, &rejected, &error),
        "task requirement without a registered remote Provider must be rejected");

  std::ifstream input(path, std::ios::binary);
  const std::string source((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
  check(!parse_scenario_json("{ invalid", &rejected, &error),
        "malformed JSON should be rejected");

  std::string changed = source;
  const std::string version = "\"schema_version\": 1";
  const auto version_at = changed.find(version);
  check(version_at != std::string::npos, "sample has an explicit schema version");
  if (version_at != std::string::npos) {
    changed.replace(version_at, version.size(), "\"schema_version\": 2");
    check(!parse_scenario_json(changed, &rejected, &error),
          "unsupported schema version should be rejected");
  }

  changed = source;
  const std::string duration = "\"duration_ns\": 5000";
  const auto duration_at = changed.find(duration);
  check(duration_at != std::string::npos,
        "sample has an explicit simulation duration");
  if (duration_at != std::string::npos)
    changed.replace(duration_at, duration.size(), "\"duration_ns\": 1020");
  const auto events_at = changed.find("\"events\": [");
  const auto events_end = changed.find("],\n  \"energy\"", events_at);
  check(events_at != std::string::npos && events_end != std::string::npos,
        "sample has a removable event list");
  if (events_at != std::string::npos && events_end != std::string::npos)
    changed.replace(events_at, events_end - events_at + 1U,
                     "\"events\": []");
  check(!parse_scenario_json(changed, &rejected, &error),
        "duration must budget provider discovery and task execution windows");

  changed = source;
  const std::string topology = "\"topology\": \"chain\"";
  const auto topology_at = changed.find(topology);
  check(topology_at != std::string::npos, "sample has a network topology");
  if (topology_at != std::string::npos) {
    changed.replace(topology_at, topology.size(),
                    "\"topology\": \"unknown\"");
    check(!parse_scenario_json(changed, &rejected, &error),
          "unknown topology should be rejected");
  }

  for (const char *topology_name : {"full", "ring", "star"}) {
    changed = source;
    const std::string replacement =
        std::string("\"topology\": \"") + topology_name + "\"";
    const auto at = changed.find(topology);
    check(at != std::string::npos, "sample topology should be replaceable");
    if (at != std::string::npos) {
      changed.replace(at, topology.size(), replacement);
      check(parse_scenario_json(changed, &rejected, &error),
            "supported topology should be accepted");
    }
  }
  changed = source;
  const auto grid_at = changed.find(topology);
  if (grid_at != std::string::npos) {
    changed.replace(grid_at, topology.size(), "\"topology\": \"grid\"");
    const auto network_at = changed.find("\"network\": {");
    if (network_at != std::string::npos)
      changed.insert(network_at + std::string("\"network\": {").size(),
                     "\n    \"grid_columns\": 2,");
    check(parse_scenario_json(changed, &rejected, &error),
          "grid topology should be accepted with configured columns");
  }
  changed = source;
  const auto explicit_at = changed.find(topology);
  if (explicit_at != std::string::npos) {
    changed.replace(explicit_at, topology.size(),
                    "\"topology\": \"explicit\"");
    const auto latency_at = changed.find("\"latency_ns\": 1");
    if (latency_at != std::string::npos)
      changed.insert(latency_at,
          "\"links\": [[0, 1], [1, 2]],\n    ");
    check(parse_scenario_json(changed, &rejected, &error),
          "explicit sparse links should be accepted");
  }

  changed = source;
  changed.insert(changed.find_last_of('}'), ",\"unexpected\":true");
  check(!parse_scenario_json(changed, &rejected, &error),
        "unknown top-level fields should be rejected");

  if (failures != 0) {
    std::fprintf(stderr, "%d scenario configuration checks failed\n", failures);
    return 1;
  }
  std::puts("scenario configuration checks passed");
  return 0;
}
