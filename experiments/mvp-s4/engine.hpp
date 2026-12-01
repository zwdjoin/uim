#pragma once
#include "../mvp-s3/mesh.hpp"
#include <cstdint>
#include <vector>
namespace uim_s4 {
struct SampleRecord { std::uint64_t device_id; std::uint64_t time_ns; std::int32_t temperature_mdegc; };
struct Result {
 unsigned cores; unsigned baseline_samples; unsigned offline_samples; bool replay_equal;
 std::vector<SampleRecord> baseline, offline;
 unsigned network_nodes; std::vector<uim_s3::Delivery> network_deliveries;
 uim_s3::Stats network_stats; uim_s3::EnergyTotals network_energy;
 std::vector<uim_s3::EnergyTotals> network_device_energy;
 uim_s3::EnergyTotals first_device_energy; bool network_recovered;
};
Result run();
}
