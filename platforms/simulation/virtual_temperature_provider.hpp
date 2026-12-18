#ifndef UIM_SIMULATION_VIRTUAL_TEMPERATURE_PROVIDER_HPP
#define UIM_SIMULATION_VIRTUAL_TEMPERATURE_PROVIDER_HPP

#include <array>
#include <cstddef>
#include <cstdint>

namespace uim::platforms::simulation {

struct TemperatureResponsePlan {
  std::uint32_t outcome;
  std::uint32_t result_code;
  std::uint64_t delay_ns;
  std::size_t result_size;
  bool duplicate;
  bool silent;
  std::array<unsigned char, 4> result;
};

struct TemperatureCancelPlan {
  std::uint64_t delay_ns;
  bool silent;
};

struct VirtualTemperatureProviderConfig {
  std::uint64_t provider_id = 1;
  /* The legacy class name is retained; a provider instance serves one
     registered environmental capability and one int32 observation kind. */
  std::uint32_t operation_kind = 1;
  std::uint32_t capability_kind = 1;
  unsigned char request_code = static_cast<unsigned char>('T');
  std::int32_t initial_milli_celsius = 20000;
  std::int32_t step_milli_celsius = 250;
  std::uint64_t delayed_sequence = 0;
  std::uint64_t delay_ns = 0;
  std::uint64_t failure_sequence = 0;
  std::uint64_t duplicate_sequence = 0;
  std::uint64_t silent_sequence = 0;
  std::uint64_t cancel_silent_sequence = 0;
  std::uint64_t cancel_delay_ns = 0;
  std::uint64_t late_cancel_ack_delay_ns = 0;
};

class VirtualTemperatureProvider final {
public:
  explicit VirtualTemperatureProvider(
      VirtualTemperatureProviderConfig config) noexcept;
  VirtualTemperatureProvider(const VirtualTemperatureProvider &) = delete;
  VirtualTemperatureProvider &
  operator=(const VirtualTemperatureProvider &) = delete;

  [[nodiscard]] std::uint64_t provider_id() const noexcept;
  [[nodiscard]] bool plan_response(std::uint64_t provider_id,
                                   std::uint64_t sequence, const void *request,
                                   std::size_t request_size,
                                   TemperatureResponsePlan *out) const noexcept;
  [[nodiscard]] bool plan_operation_response(
      std::uint32_t operation_kind, std::uint64_t provider_id,
      std::uint64_t sequence, const void *request, std::size_t request_size,
      TemperatureResponsePlan *out) const noexcept;
  [[nodiscard]] bool plan_cancel(std::uint64_t sequence,
                                 TemperatureCancelPlan *out) const noexcept;

private:
  VirtualTemperatureProviderConfig config_;
};

} // namespace uim::platforms::simulation

#endif // UIM_SIMULATION_VIRTUAL_TEMPERATURE_PROVIDER_HPP
