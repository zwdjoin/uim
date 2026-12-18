#ifndef UIM_SIMULATOR_APPS_SCENARIO_CONFIG_HPP
#define UIM_SIMULATOR_APPS_SCENARIO_CONFIG_HPP

#include "runtime_session.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace uim::simulator::apps {

enum class ScenarioEventKind {
  LinkDown,
  LinkUp,
  DeviceOffline,
  DeviceOnline,
  DeviceSleep,
};

struct ScenarioEvent {
  std::uint64_t time_ns = 0U;
  std::size_t input_sequence = 0U;
  ScenarioEventKind kind = ScenarioEventKind::LinkDown;
  std::size_t first = 0U;
  std::size_t second = 0U;
  std::uint64_t duration_ns = 0U;
};

struct ScenarioConfig {
  std::string scenario_id;
  std::uint64_t seed = 0U;
  std::uint64_t duration_ns = 0U;
  std::uint64_t random_draws = 0U;
  std::size_t task_count = 0U;
  std::size_t task_concurrency = 1U;
  std::vector<std::string> device_ids;
  std::vector<unsigned char> device_initially_online;
  std::vector<std::size_t> temperature_provider_devices;
  std::vector<std::size_t> environment_provider_devices;
  std::vector<std::uint32_t> task_capability_kinds;
  std::vector<ScenarioEvent> events;
  std::string canonical_json;
  uim::platforms::simulation::RuntimeSessionConfig session;
};

[[nodiscard]] bool parse_scenario_json(std::string_view text,
                                       ScenarioConfig *out,
                                       std::string *error) noexcept;
[[nodiscard]] bool load_scenario_file(const std::string &path,
                                      ScenarioConfig *out,
                                      std::string *error) noexcept;

} // namespace uim::simulator::apps

#endif
