#pragma once
#include "des_loop.hpp"
#include "scenario_config.hpp"

namespace uim::simulator::apps {
// Called on the session owner thread, only between DES dispatches.
// Returning false requests cancellation and the normal drain/close sequence.
using Observer = bool (*)(const platforms::simulation::SimulationRuntimeSession &,
                          const ScenarioConfig &);
using ControlBoundary = uim::sim::RunBoundary;
struct ControlContext {
  void* worker_context = nullptr;
  bool scenario_event_pending = false;
};
int run_collaboration(int argc, char **argv, Observer observer,
                      ControlBoundary control = nullptr,
                      void* control_context = nullptr);
const char *capability_name(std::uint32_t kind);
} // namespace uim::simulator::apps
