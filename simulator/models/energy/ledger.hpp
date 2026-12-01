#pragma once

#include <cstdint>

namespace uim_energy {

// Hardware-independent experiment parameters. Power is expressed in uW and
// energy in uJ; the simulator supplies monotonic virtual nanoseconds.
struct Config {
  std::uint64_t initial_uj = 1000000;
  std::uint64_t tx_uj = 100;
  std::uint64_t rx_uj = 50;
  std::uint64_t sample_uj = 25;
  std::uint64_t idle_uw = 10;
  std::uint64_t sleep_uw = 1;
};

struct Snapshot {
  std::uint64_t initial_uj = 0;
  std::uint64_t remaining_uj = 0;
  std::uint64_t tx_uj = 0;
  std::uint64_t rx_uj = 0;
  std::uint64_t sample_uj = 0;
  std::uint64_t idle_uj = 0;
  std::uint64_t sleep_uj = 0;
  std::uint64_t denied = 0;
  std::uint64_t consumed_uj() const;
};

enum class Action { TX, RX, SAMPLE };

class Ledger {
 public:
  explicit Ledger(Config config = {});

  // Integrate idle/sleep power exactly to integer microjoules. Fractional
  // energy is retained separately for each mode, making split runs replayable.
  bool advance_to(std::uint64_t virtual_time_ns, bool sleeping = false);
  bool consume(Action action);
  const Snapshot& snapshot() const { return state_; }
  const Config& config() const { return config_; }

 private:
  Config config_;
  Snapshot state_;
  std::uint64_t last_time_ns_ = 0;
  std::uint64_t idle_remainder_ = 0;
  std::uint64_t sleep_remainder_ = 0;
};

}  // namespace uim_energy
