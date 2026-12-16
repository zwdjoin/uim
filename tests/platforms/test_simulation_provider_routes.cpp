#include "provider_route_table.hpp"
#include "des_loop.hpp"
#include "runtime_host.hpp"

#include <cstdio>

using namespace uim::platforms::simulation;

class Endpoint final : public ProviderEndpoint {
public:
  bool plan_response(std::uint64_t, std::uint32_t, std::uint64_t, const void *,
                     std::size_t, ProviderResponsePlan *) const noexcept override {
    return true;
  }
  bool plan_cancel(std::uint64_t, std::uint32_t, std::uint64_t,
                   ProviderCancelPlan *) const noexcept override { return true; }
};
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
struct OpenAttempt {
  bool success;
  bool closed;
  RuntimeHostStatus status;
  std::int32_t core_status;
};

OpenAttempt try_host_open(SimulationClockTimerHal &hal,
                          VirtualTemperatureProvider &provider,
                          std::uint64_t budget) {
  RuntimeHostConfig config{};
  config.owner_key = budget + 1000U;
  config.allocator_budget_bytes = budget;
  config.event_capacity = 8U;
  config.max_event_payload_bytes = 64U;
  config.timer_capacity = 1U;
  config.operation_capacity = 1U;
  config.completion_capacity = 1U;
  config.max_request_bytes = 1U;
  config.max_result_bytes = 4U;
  config.max_timer_events_per_poll = 4U;
  config.sample_capacity = 8U;
  config.service_iteration_limit = 8U;
  config.operation_kind = 7U;
  SimulationRuntimeHost host(hal, provider, config);
  const RuntimeHostStatus status = host.open();
  const std::int32_t core_status = host.last_core_status();
  const bool closed = host.close() == RuntimeHostStatus::Ok;
  return {status == RuntimeHostStatus::Ok, closed, status, core_status};
}

int main() {
  ProviderRouteTable routes;
  Endpoint a, b;
  CHECK(routes.configure(1));
  CHECK(routes.add(7, 2, &a));
  CHECK(!routes.add(7, 3, &b));
  CHECK(routes.resolve(7, 2) == &a);
  CHECK(routes.resolve(7, 3) == nullptr);
  CHECK(!routes.add(8, 2, &b));
  CHECK(routes.replace(7, 3, &b));
  CHECK(routes.resolve(7, 2) == nullptr);
  CHECK(routes.resolve(7, 3) == &b);
  CHECK(routes.remove(7));
  CHECK(routes.size() == 0);

  /* Binary search the exact minimum allocator budget. One byte below the
     successful threshold fails the final Registry allocation, after Runtime
     open has completed, and verifies reverse-order rollback. */
  uim::sim::DesLoop loop(0U, 4U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 502U;
  VirtualTemperatureProvider provider(provider_config);
  std::uint64_t low = 0U, high = 1U;
  OpenAttempt attempt = try_host_open(hal, provider, high);
  while (!attempt.success && high < (UINT64_C(1) << 20U)) {
    low = high;
    high *= 2U;
    attempt = try_host_open(hal, provider, high);
  }
  CHECK(attempt.success && attempt.closed);
  while (high - low > 1U) {
    const std::uint64_t middle = low + (high - low) / 2U;
    attempt = try_host_open(hal, provider, middle);
    if (attempt.success) high = middle;
    else low = middle;
  }
  attempt = try_host_open(hal, provider, high - 1U);
  CHECK(!attempt.success && attempt.closed &&
        attempt.status == RuntimeHostStatus::Capacity &&
        attempt.core_status == UIM_ERR_BUDGET_EXCEEDED);
  std::puts("PASS fixed Provider route table exact matching and replacement");
  return 0;
}
