#include "collaboration.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdint>
#include <fcntl.h>
#include <poll.h>
#include <string>
#include <string_view>
#include <thread>
#include <unistd.h>

namespace {
using namespace uim::platforms::simulation;
using namespace uim::simulator::apps;
using nlohmann::json;

volatile std::sig_atomic_t stopping = 0;
void on_stop(int) { stopping = 1; }

struct InteractiveControl {
  bool paused = false;
  bool stepping = false;
  std::uint64_t step_target = 0;
  bool waiting_for_scenario_event = false;
  std::string input;
};

void control_event(const char* kind, std::uint64_t time_ns) {
  std::puts(json{{"type", "event"}, {"time_ns", time_ns},
                 {"kind", kind}, {"control", true}}
                .dump()
                .c_str());
}

bool read_control(InteractiveControl* control, std::uint64_t now_ns,
                  std::uint64_t next_event_ns, std::uint64_t original_end_ns,
                  std::uint64_t safe_end_ns,
                  bool safe_end_is_scenario_event,
                  std::uint64_t* active_end_ns) {
  if (control == nullptr || active_end_ns == nullptr) return false;
  if (!safe_end_is_scenario_event && control->waiting_for_scenario_event)
    control->waiting_for_scenario_event = false;
  pollfd input_fd{STDIN_FILENO, POLLIN, 0};
  const int ready = ::poll(&input_fd, 1, control->paused ? 100 : 0);
  if (ready > 0 && (input_fd.revents & (POLLIN | POLLHUP)) != 0) {
    char bytes[512];
    const ssize_t count = ::read(STDIN_FILENO, bytes, sizeof(bytes));
    if (count > 0) control->input.append(bytes, static_cast<std::size_t>(count));
    if (control->input.size() > 4096U) return false;
  }
  const std::size_t newline = control->input.find('\n');
  if (newline != std::string::npos) {
    const std::string line = control->input.substr(0, newline);
    control->input.erase(0, newline + 1U);
    try {
      const json command = json::parse(line);
      const std::string op = command.at("op").get<std::string>();
      if (op == "pause" && !control->paused && !control->stepping) {
        control->paused = true;
        control_event("control_paused", now_ns);
      } else if (op == "resume" && control->paused) {
        control->paused = false;
        *active_end_ns = std::max(original_end_ns, now_ns);
        control_event("control_resumed", now_ns);
      } else if (op == "step_event" && control->paused && !control->stepping) {
        control->paused = false;
        control->stepping = true;
        control->waiting_for_scenario_event = false;
        control->step_target = next_event_ns <= safe_end_ns
            ? next_event_ns
            : (safe_end_is_scenario_event ? safe_end_ns : now_ns);
        if (safe_end_is_scenario_event && next_event_ns >= safe_end_ns)
          control->waiting_for_scenario_event = true;
        control_event("control_step_started", now_ns);
      } else if (op == "step_time" && control->paused && !control->stepping) {
        const std::uint64_t amount = command.at("step_ns").get<std::uint64_t>();
        if (amount == 0U || amount > UINT64_MAX - now_ns) return false;
        control->paused = false;
        control->stepping = true;
        control->waiting_for_scenario_event = false;
        control->step_target = std::min(safe_end_ns, now_ns + amount);
        if (safe_end_is_scenario_event && now_ns + amount >= safe_end_ns)
          control->waiting_for_scenario_event = true;
        control_event("control_step_started", now_ns);
      } else if (op == "stop") {
        stopping = 1;
        return false;
      }
    } catch (const json::exception&) {
      return false;
    }
  }

  if (control->stepping) {
    if (now_ns >= control->step_target && !control->waiting_for_scenario_event) {
      control->stepping = false;
      control->paused = true;
      control_event("control_step_completed", now_ns);
      control_event("control_paused", now_ns);
    } else {
      *active_end_ns = control->step_target;
    }
  }
  while (control->paused && !stopping) {
    if (!read_control(control, now_ns, next_event_ns, original_end_ns,
                      safe_end_ns, safe_end_is_scenario_event,
                      active_end_ns))
      return false;
  }
  return !stopping;
}

bool control_boundary(std::uint64_t now_ns, std::uint64_t next_event_ns,
                      std::uint64_t original_end_ns,
                      std::uint64_t safe_end_ns,
                      bool safe_end_is_scenario_event,
                      std::uint64_t* active_end_ns, void* context) noexcept {
  try {
    auto* state = static_cast<ControlContext*>(context);
    if (state == nullptr) return false;
    const bool result = read_control(
                        static_cast<InteractiveControl*>(state->worker_context), now_ns,
                        next_event_ns, original_end_ns, safe_end_ns,
                        safe_end_is_scenario_event,
                        active_end_ns);
    if (state->worker_context != nullptr && safe_end_is_scenario_event) {
      auto* control = static_cast<InteractiveControl*>(state->worker_context);
      if (control->waiting_for_scenario_event && now_ns >= control->step_target)
        state->scenario_event_pending = true;
    }
    return result;
  } catch (...) {
    stopping = 1;
    return false;
  }
}

json inspect(const SimulationRuntimeSession &session, std::size_t i,
             const std::string &id) {
  json device{{"index", i}, {"id", id}};
  bool flag = false;
  if (session.device_network_online(i, &flag)) device["online"] = flag;
  if (session.device_sleeping(i, &flag)) device["sleeping"] = flag;
  RuntimeHostMetrics metrics{};
  if (session.device_metrics(i, &metrics)) {
    device["metrics"] = {
        {"provider_requests", metrics.provider_requests},
        {"provider_responses", metrics.provider_responses},
        {"core_allocator_current_bytes", metrics.core_allocator_current_bytes},
        {"core_allocator_peak_bytes", metrics.core_allocator_peak_bytes}};
  }
  RuntimeVirtualEnergyMetrics energy{};
  if (session.device_virtual_energy(i, &energy)) {
    device["energy"] = {{"tx_uj", energy.tx_uj}, {"rx_uj", energy.rx_uj},
                        {"idle_uj", energy.idle_uj}, {"sleep_uj", energy.sleep_uj},
                        {"compute_uj", energy.compute_uj}};
  }
  std::uint64_t count = 0;
  if (session.capability_count(i, &count) == UIM_OK) {
    auto &names = device["capabilities"] = json::array();
    auto &providers = device["providers"] = json::array();
    for (std::uint64_t j = 0; j < count; ++j) {
      uim_capability_id_v1_t key{};
      uim_capability_view_v1_t view{};
      view.struct_size = sizeof(view);
      view.abi_version = UIM_CAPABILITY_ABI_VERSION_1;
      if (session.capability_at(i, j, &key, &view) != UIM_OK) {
        names = providers = nullptr;
        break;
      }
      names.push_back(capability_name(view.capability_kind));
      providers.push_back(std::to_string(view.logical_provider_id));
    }
  }
  if (session.identity_neighbor_count(i, &count) == UIM_OK) {
    auto &neighbors = device["neighbors"] = json::array();
    for (std::uint64_t j = 0; j < count; ++j) {
      uim_core_identity_neighbor_v1_t peer{};
      peer.struct_size = sizeof(peer);
      peer.abi_version = UIM_CORE_IDENTITY_ABI_VERSION_1;
      if (session.identity_neighbor_at(i, j, &peer) != UIM_OK) {
        neighbors = nullptr;
        break;
      }
      neighbors.push_back(std::to_string(peer.transport_address));
    }
  }
  return device;
}

bool snapshot(const SimulationRuntimeSession &session, const ScenarioConfig &config) {
  if (stopping) return false;
  json devices = json::array(), links = json::array();
  for (std::size_t i = 0; i < config.device_ids.size(); ++i) {
    devices.push_back(inspect(session, i, config.device_ids[i]));
    std::size_t count = 0;
    if (!session.network_direct_peer_count(i, &count)) {
      links = nullptr;
      continue;
    }
    // Scenario links are bidirectional. Report each active pair once.
    for (std::size_t j = 0; !links.is_null() && j < count; ++j) {
      std::size_t peer = 0;
      if (!session.network_direct_peer_at(i, j, &peer)) links = nullptr;
      else if (i < peer) links.push_back({i, peer});
    }
  }
  json frame{{"type", "snapshot"}, {"time_ns", session.now_ns()},
             {"devices", std::move(devices)}, {"links", std::move(links)}};
  std::puts(frame.dump().c_str());
  // Bound presentation delay even for scenarios with thousands of events.
  static unsigned paced_frames = 0;
  if (paced_frames++ < 16)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  return !stopping;
}
} // namespace

int main(int argc, char **argv) {
  if (argc != 3) return 2;
  const std::string_view command(argv[1]);
  if (command == "--validate") {
    ScenarioConfig config;
    std::string error;
    if (!load_scenario_file(argv[2], &config, &error)) {
      std::fprintf(stderr, "%s\n", error.c_str());
      return 2;
    }
    std::puts("{\"type\":\"validated\",\"time_ns\":0}");
    return 0;
  }
  if (command != "--scenario") return 2;
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  std::signal(SIGTERM, on_stop);
  std::signal(SIGINT, on_stop);
  const bool interactive = [] {
    const char* enabled = std::getenv("UIM_INTERACTIVE_CONTROL");
    return enabled != nullptr && std::string_view(enabled) == "1";
  }();
  if (!interactive) return run_collaboration(argc, argv, snapshot);
  const int old_flags = ::fcntl(STDIN_FILENO, F_GETFL, 0);
  if (old_flags >= 0) (void)::fcntl(STDIN_FILENO, F_SETFL, old_flags | O_NONBLOCK);
  InteractiveControl control{};
  ControlContext context{&control, false};
  return run_collaboration(argc, argv, snapshot, control_boundary, &context);
}
