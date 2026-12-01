#include "engine.hpp"
#include <iostream>
#include <set>
int main() {
  try {
    const auto a = uim_s4::run();
    const auto b = uim_s4::run();
    if (a.cores != 100 || a.baseline_samples != 100 ||
        a.offline_samples != 99 || !a.replay_equal ||
        b.cores != a.cores || b.baseline_samples != a.baseline_samples ||
        b.offline_samples != a.offline_samples || !b.replay_equal ||
        a.baseline.size() != 100 || a.offline.size() != 99 ||
        b.baseline.size() != 100 || b.offline.size() != 99 ||
        a.network_nodes != 100 || a.network_deliveries.size() != 2 ||
        !a.network_recovered || !a.network_stats.tx || !a.network_stats.rx ||
        !a.network_stats.forwarded || !a.network_stats.drop_link ||
        !a.network_stats.drop_offline || a.network_stats.drop_ttl ||
        a.network_stats.drop_energy ||
        a.network_stats.drop_sleep ||
        a.network_energy.initial_uj != 100000000 ||
        a.network_energy.remaining_uj != 99909925 ||
        a.network_energy.tx_uj != a.network_stats.tx * 100 ||
        a.network_energy.rx_uj != a.network_stats.rx * 50 ||
        a.network_energy.sample_uj != 75 || a.network_energy.idle_uj != 1000 ||
        a.network_energy.sleep_uj != 0 ||
        a.network_energy.consumed_uj() != 90075 ||
        a.network_device_energy.size() != 100 ||
        a.first_device_energy.initial_uj != 1000000 ||
        a.first_device_energy.remaining_uj != 999165 ||
        a.network_energy.remaining_uj != b.network_energy.remaining_uj) return 1;
    for (std::size_t i = 0; i < a.network_device_energy.size(); ++i) {
      const auto& energy = a.network_device_energy[i];
      if (energy.initial_uj != 1000000 || energy.remaining_uj > energy.initial_uj ||
          energy.consumed_uj() != energy.tx_uj + energy.rx_uj + energy.sample_uj +
                                   energy.idle_uj + energy.sleep_uj ||
          energy.remaining_uj != b.network_device_energy[i].remaining_uj) return 1;
    }
    std::set<std::uint64_t> ids;
    for (std::size_t i = 0; i < a.baseline.size(); ++i) {
      const auto& s = a.baseline[i];
      if (s.device_id != i + 1 || !ids.insert(s.device_id).second) return 1;
    }
    for (std::size_t i = 0; i < a.offline.size(); ++i) {
      const auto expected_id = i < 49 ? i + 1 : i + 2;
      if (a.offline[i].device_id != expected_id || expected_id == 50) return 1;
    }
    for (std::size_t i = 0; i < 100; ++i) {
      if (a.baseline[i].device_id != b.baseline[i].device_id ||
          a.baseline[i].time_ns != b.baseline[i].time_ns ||
          a.baseline[i].temperature_mdegc != b.baseline[i].temperature_mdegc) return 1;
    }
    for (std::size_t i = 0; i < 99; ++i) {
      if (a.offline[i].device_id != b.offline[i].device_id ||
          a.offline[i].time_ns != b.offline[i].time_ns ||
          a.offline[i].temperature_mdegc != b.offline[i].temperature_mdegc) return 1;
    }
    return 0;
  } catch (...) {
    std::cerr << "S4 partial execution failed\n";
    return 1;
  }
}
