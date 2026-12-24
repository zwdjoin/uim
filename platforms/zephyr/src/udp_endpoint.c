#include <uim/zephyr_udp_endpoint.h>

#include <errno.h>
#include <string.h>

static int address_is_zero(const uint8_t address[16]) {
  size_t i;
  for (i = 0U; i < 16U; ++i) {
    if (address[i] != 0U) return 0;
  }
  return 1;
}

static int address_is_multicast(const uint8_t address[16]) {
  return address[0] == 0xffU;
}

static int address_is_link_local(const uint8_t address[16]) {
  return address[0] == 0xfeU && (address[1] & 0xc0U) == 0x80U;
}

static int endpoint_equal(const uint8_t left[16], uint16_t left_port,
                          uint32_t left_scope, const uint8_t right[16],
                          uint16_t right_port, uint32_t right_scope) {
  return left_port == right_port &&
         (!address_is_link_local(left) || left_scope == right_scope) &&
         memcmp(left, right, 16U) == 0;
}

int uim_zephyr_udp_ipv6_config_validate(
    const uim_zephyr_udp_ipv6_config_t *config, size_t peer_capacity) {
  size_t i;
  size_t j;
  if (config == NULL || config->local_locator == 0U ||
      config->local_locator == UINT64_MAX || config->reserved != 0U ||
      config->local_port_host_order == 0U ||
      address_is_zero(config->local_address) ||
      address_is_multicast(config->local_address) ||
      (address_is_link_local(config->local_address) &&
       config->local_scope_id == 0U) ||
      config->peer_count > peer_capacity ||
      (config->peer_count != 0U && config->peers == NULL))
    return -EINVAL;

  for (i = 0U; i < config->peer_count; ++i) {
    const uim_zephyr_udp_ipv6_peer_t *peer = &config->peers[i];
    if (peer->locator == 0U || peer->locator == UINT64_MAX ||
        peer->port_host_order == 0U || address_is_zero(peer->address) ||
        address_is_multicast(peer->address) ||
        (address_is_link_local(peer->address) && peer->scope_id == 0U) ||
        peer->reserved != 0U || peer->locator == config->local_locator ||
        endpoint_equal(peer->address, peer->port_host_order, peer->scope_id,
                       config->local_address, config->local_port_host_order,
                       config->local_scope_id))
      return -EINVAL;
    for (j = 0U; j < i; ++j) {
      const uim_zephyr_udp_ipv6_peer_t *prior = &config->peers[j];
      if (peer->locator == prior->locator) return -EEXIST;
      if (endpoint_equal(peer->address, peer->port_host_order, peer->scope_id,
                         prior->address, prior->port_host_order,
                         prior->scope_id))
        return -EADDRINUSE;
    }
  }
  return 0;
}

int uim_zephyr_udp_ipv6_peer_index(
    const uim_zephyr_udp_ipv6_peer_t *peers, size_t peer_count,
    uint64_t locator) {
  size_t i;
  if (peers == NULL || locator == 0U) return -1;
  for (i = 0U; i < peer_count; ++i) {
    if (peers[i].locator == locator) return (int)i;
  }
  return -1;
}

int uim_zephyr_udp_ipv6_endpoint_matches(
    const uim_zephyr_udp_ipv6_peer_t *peer, const uint8_t address[16],
    uint16_t port_host_order, uint32_t scope_id) {
  if (peer == NULL || address == NULL) return 0;
  return endpoint_equal(peer->address, peer->port_host_order, peer->scope_id,
                        address, port_host_order, scope_id);
}
