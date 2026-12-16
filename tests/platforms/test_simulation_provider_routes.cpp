#include "provider_route_table.hpp"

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
  std::puts("PASS fixed Provider route table exact matching and replacement");
  return 0;
}
