#ifndef UIM_SIMULATION_PROVIDER_ROUTE_TABLE_HPP
#define UIM_SIMULATION_PROVIDER_ROUTE_TABLE_HPP

#include "provider_endpoint.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace uim::platforms::simulation {

class ProviderRouteTable final {
public:
  ProviderRouteTable() = default;
  ProviderRouteTable(const ProviderRouteTable &) = delete;
  ProviderRouteTable &operator=(const ProviderRouteTable &) = delete;
  [[nodiscard]] bool configure(std::size_t capacity) noexcept;
  [[nodiscard]] bool add(std::uint64_t provider_id, std::uint32_t operation_kind,
                         ProviderEndpoint *endpoint) noexcept;
  [[nodiscard]] bool replace(std::uint64_t provider_id,
                             std::uint32_t operation_kind,
                             ProviderEndpoint *endpoint) noexcept;
  [[nodiscard]] bool remove(std::uint64_t provider_id) noexcept;
  [[nodiscard]] ProviderEndpoint *resolve(std::uint64_t provider_id,
                                          std::uint32_t operation_kind) const noexcept;
  [[nodiscard]] std::size_t capacity() const noexcept;
  [[nodiscard]] std::size_t size() const noexcept;
  [[nodiscard]] std::uint64_t backing_storage_bytes() const noexcept;
private:
  struct Route {
    std::uint64_t provider_id = 0;
    std::uint32_t operation_kind = 0;
    ProviderEndpoint *endpoint = nullptr;
  };
  std::vector<Route> routes_;
  std::size_t active_ = 0;
};

} // namespace uim::platforms::simulation
#endif
