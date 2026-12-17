#include "provider_route_table.hpp"
#include "uim/core_provider_registry.h"

#include <algorithm>
#include <limits>

namespace uim::platforms::simulation {

static_assert(sizeof(uim_provider_registry_config_v1_t) == 32,
              "Provider Registry C/C++ config layout");
static_assert(sizeof(uim_provider_descriptor_v1_t) == 72,
              "Provider Registry C/C++ descriptor layout");
static_assert(sizeof(uim_provider_view_v1_t) == 72,
              "Provider Registry C/C++ view layout");

bool ProviderRouteTable::configure(std::size_t capacity) noexcept {
  if (capacity == 0U || active_ != 0U || capacity > routes_.max_size())
    return false;
  if (routes_.size() == capacity) return true;
  if (!routes_.empty()) return false;
  try { routes_.resize(capacity); } catch (...) { return false; }
  return true;
}
bool ProviderRouteTable::add(std::uint64_t id, std::uint32_t kind,
                             ProviderEndpoint *endpoint) noexcept {
  if (id == 0U || kind == 0U || endpoint == nullptr || routes_.empty()) return false;
  for (const auto &r : routes_)
    if (r.endpoint != nullptr && r.provider_id == id) return false;
  for (auto &r : routes_) if (r.endpoint == nullptr) {
    r.provider_id = id; r.operation_kind = kind; r.endpoint = endpoint; ++active_;
    return true;
  }
  return false;
}
bool ProviderRouteTable::replace(std::uint64_t id, std::uint32_t kind,
                                 ProviderEndpoint *endpoint) noexcept {
  if (id == 0U || kind == 0U || endpoint == nullptr) return false;
  for (auto &r : routes_) if (r.endpoint != nullptr && r.provider_id == id) {
    r.operation_kind = kind; r.endpoint = endpoint; return true;
  }
  return false;
}
bool ProviderRouteTable::remove(std::uint64_t id) noexcept {
  for (auto &r : routes_) if (r.endpoint != nullptr && r.provider_id == id) {
    r = Route{}; --active_; return true;
  }
  return false;
}
ProviderEndpoint *ProviderRouteTable::resolve(std::uint64_t id,
                                              std::uint32_t kind) const noexcept {
  for (const auto &r : routes_)
    if (r.endpoint != nullptr && r.provider_id == id && r.operation_kind == kind)
      return r.endpoint;
  return nullptr;
}
std::size_t ProviderRouteTable::capacity() const noexcept { return routes_.size(); }
std::size_t ProviderRouteTable::size() const noexcept { return active_; }
std::uint64_t ProviderRouteTable::backing_storage_bytes() const noexcept {
  return static_cast<std::uint64_t>(routes_.capacity()) *
         static_cast<std::uint64_t>(sizeof(Route));
}
} // namespace uim::platforms::simulation
