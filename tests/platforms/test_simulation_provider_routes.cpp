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

  /* Sweep Core allocator budgets through Runtime/Registry configuration.
     Failed opens must unwind all Core-owned allocations without destructor
     termination; successful opens must close normally. */
  using namespace uim::platforms::simulation;
  uim::sim::DesLoop loop(0U, 4U);
  SimulationClockTimerHal hal(loop.clock(), loop.scheduler(), 1U);
  VirtualTemperatureProviderConfig provider_config{};
  provider_config.provider_id = 502U;
  VirtualTemperatureProvider provider(provider_config);
  bool saw_failure = false;
  bool saw_success = false;
  for (std::uint64_t budget = 256U; budget <= 32768U; budget += 256U) {
    RuntimeHostConfig config{};
    config.owner_key = 1000U + budget;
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
    const RuntimeHostStatus open_status = host.open();
    if (open_status == RuntimeHostStatus::Ok) {
      saw_success = true;
      CHECK(host.close() == RuntimeHostStatus::Ok);
    } else {
      saw_failure = true;
      CHECK(open_status == RuntimeHostStatus::Capacity);
      CHECK(host.close() == RuntimeHostStatus::Ok);
    }
  }
  CHECK(saw_failure && saw_success);
  std::puts("PASS fixed Provider route table exact matching and replacement");
  return 0;
}
