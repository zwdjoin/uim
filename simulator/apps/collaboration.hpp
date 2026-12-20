#pragma once
#include "scenario_config.hpp"

namespace uim::simulator::apps {
// Called on the session owner thread, only between DES dispatches.
// Returning false requests cancellation and the normal drain/close sequence.
using Observer = bool (*)(const platforms::simulation::SimulationRuntimeSession &,
                          const ScenarioConfig &);
int run_collaboration(int argc, char **argv, Observer observer);
const char *capability_name(std::uint32_t kind);
} // namespace uim::simulator::apps
