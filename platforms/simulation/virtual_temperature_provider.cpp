#include "virtual_temperature_provider.hpp"

#include "uim/core_runtime.h"

#include <limits>

namespace uim::platforms::simulation {

VirtualTemperatureProvider::VirtualTemperatureProvider(
    VirtualTemperatureProviderConfig config) noexcept
    : config_(config) {}

std::uint64_t VirtualTemperatureProvider::provider_id() const noexcept {
  return config_.provider_id;
}

bool VirtualTemperatureProvider::plan_response(
    std::uint64_t provider_id, std::uint64_t sequence, const void *request,
    std::size_t request_size, TemperatureResponsePlan *out) const noexcept {
  return plan_operation_response(config_.operation_kind, provider_id,
                                 sequence, request, request_size, out);
}

bool VirtualTemperatureProvider::plan_operation_response(
    std::uint32_t operation_kind, std::uint64_t provider_id,
    std::uint64_t sequence, const void *request, std::size_t request_size,
    TemperatureResponsePlan *out) const noexcept {
  (void)operation_kind;
  if (out == nullptr || provider_id != config_.provider_id || sequence == 0U ||
      request == nullptr || request_size != 1U ||
      *static_cast<const unsigned char *>(request) != config_.request_code) {
    return false;
  }

  TemperatureResponsePlan plan{};
  plan.outcome = UIM_PROVIDER_OUTCOME_SUCCESS;
  plan.result_size = sizeof(std::int32_t);
  plan.delay_ns = sequence == config_.delayed_sequence ? config_.delay_ns : 0U;
  plan.duplicate = sequence == config_.duplicate_sequence;
  plan.silent = sequence == config_.silent_sequence;
  if (sequence == config_.failure_sequence) {
    plan.outcome = UIM_PROVIDER_OUTCOME_FAILURE;
    plan.result_code = 1U;
    plan.result_size = 0U;
  } else {
    const std::int64_t initial = config_.initial_milli_celsius;
    const std::int64_t step = config_.step_milli_celsius;
    const std::uint64_t ticks = sequence - 1U;
    bool overflow = false;
    std::int64_t value = initial;
    if (step > 0) {
      const std::uint64_t room = static_cast<std::uint64_t>(
          (static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::max()) -
           initial) /
          step);
      overflow = ticks > room;
    } else if (step < 0) {
      const std::uint64_t room = static_cast<std::uint64_t>(
          (initial - static_cast<std::int64_t>(
                         std::numeric_limits<std::int32_t>::min())) /
          -step);
      overflow = ticks > room;
    }
    if (overflow) {
      plan.outcome = UIM_PROVIDER_OUTCOME_FAILURE;
      plan.result_code = 2U;
      plan.result_size = 0U;
    } else {
      value += static_cast<std::int64_t>(ticks) * step;
      const std::uint32_t encoded =
          static_cast<std::uint32_t>(static_cast<std::int32_t>(value));
      for (std::size_t i = 0U; i < plan.result.size(); ++i) {
        plan.result[i] = static_cast<unsigned char>(encoded >> (i * 8U));
      }
    }
  }
  if (plan.silent)
    plan.result_size = 0U;
  *out = plan;
  return true;
}

bool VirtualTemperatureProvider::plan_cancel(
    std::uint64_t sequence, TemperatureCancelPlan *out) const noexcept {
  if (out == nullptr || sequence == 0U)
    return false;
  TemperatureCancelPlan plan{};
  plan.silent = sequence == config_.cancel_silent_sequence;
  plan.delay_ns =
      plan.silent ? config_.late_cancel_ack_delay_ns : config_.cancel_delay_ns;
  *out = plan;
  return true;
}

} // namespace uim::platforms::simulation
