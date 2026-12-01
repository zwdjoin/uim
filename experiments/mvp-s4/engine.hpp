#pragma once
#include <cstdint>
#include <vector>
namespace uim_s4 {
struct SampleRecord { std::uint64_t device_id; std::uint64_t time_ns; std::int32_t temperature_mdegc; };
struct Result {
 unsigned cores; unsigned baseline_samples; unsigned offline_samples; bool replay_equal;
 std::vector<SampleRecord> baseline, offline;
};
Result run();
}
