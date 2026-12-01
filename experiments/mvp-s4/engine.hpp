#pragma once
namespace uim_s4 {
struct Result { unsigned cores; unsigned baseline_samples; unsigned offline_samples; bool replay_equal; };
Result run();
}
