#ifndef UIM_SIMULATION_PROVIDER_ENDPOINT_HPP
#define UIM_SIMULATION_PROVIDER_ENDPOINT_HPP

#include "virtual_temperature_provider.hpp"
#include "uim/core_runtime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace uim::platforms::simulation {

struct ProviderResponsePlan {
  std::uint32_t outcome = UIM_PROVIDER_OUTCOME_FAILURE;
  std::uint32_t result_code = 0;
  std::uint64_t delay_ns = 0;
  std::size_t result_size = 0;
  bool duplicate = false;
  bool silent = false;
  std::array<unsigned char, 4> result{};
};
struct ProviderCancelPlan {
  std::uint64_t delay_ns = 0;
  bool silent = false;
};

class ProviderEndpoint {
public:
  virtual ~ProviderEndpoint() = default;
  [[nodiscard]] virtual bool plan_response(
      std::uint64_t provider_id, std::uint32_t operation_kind,
      std::uint64_t sequence, const void *request, std::size_t request_size,
      ProviderResponsePlan *out) const noexcept = 0;
  [[nodiscard]] virtual bool plan_cancel(
      std::uint64_t provider_id, std::uint32_t operation_kind,
      std::uint64_t sequence, ProviderCancelPlan *out) const noexcept = 0;
};

class VirtualTemperatureEndpoint final : public ProviderEndpoint {
public:
  explicit VirtualTemperatureEndpoint(VirtualTemperatureProvider &provider) noexcept
      : provider_(provider) {}
  [[nodiscard]] bool plan_response(
      std::uint64_t provider_id, std::uint32_t operation_kind,
      std::uint64_t sequence, const void *request, std::size_t request_size,
      ProviderResponsePlan *out) const noexcept override {
    if (out == nullptr) return false;
    TemperatureResponsePlan p{};
    if (!provider_.plan_operation_response(operation_kind, provider_id,
            sequence, request, request_size, &p))
      return false;
    out->outcome = p.outcome; out->result_code = p.result_code;
    out->delay_ns = p.delay_ns; out->result_size = p.result_size;
    out->duplicate = p.duplicate; out->silent = p.silent; out->result = p.result;
    return true;
  }
  [[nodiscard]] bool plan_cancel(
      std::uint64_t provider_id, std::uint32_t operation_kind,
      std::uint64_t sequence, ProviderCancelPlan *out) const noexcept override {
    (void)provider_id; (void)operation_kind;
    if (out == nullptr) return false;
    TemperatureCancelPlan p{};
    if (!provider_.plan_cancel(sequence, &p)) return false;
    out->delay_ns = p.delay_ns; out->silent = p.silent;
    return true;
  }
private:
  VirtualTemperatureProvider &provider_;
};

} // namespace uim::platforms::simulation
#endif
