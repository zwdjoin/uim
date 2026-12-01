#include "engine.hpp"
#include <iostream>
int main() {
  try {
    const auto a = uim_s4::run();
    const auto b = uim_s4::run();
    if (a.cores != 100 || a.baseline_samples != 100 ||
        a.offline_samples != 99 || !a.replay_equal ||
        b.cores != a.cores || b.baseline_samples != a.baseline_samples ||
        b.offline_samples != a.offline_samples || !b.replay_equal) {
      std::cerr << "S4 partial contract mismatch\n";
      return 1;
    }
    return 0;
  } catch (...) {
    std::cerr << "S4 partial execution failed\n";
    return 1;
  }
}
