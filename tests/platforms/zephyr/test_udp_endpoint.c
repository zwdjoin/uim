#include <uim/zephyr_udp_endpoint.h>

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uim_zephyr_udp_ipv6_config_t config_for(
    uim_zephyr_udp_ipv6_peer_t *peers, size_t peer_count) {
  uim_zephyr_udp_ipv6_config_t config;
  memset(&config, 0, sizeof(config));
  config.local_locator = UINT64_C(0x55494d0000000001);
  config.local_address[0] = 0x20U;
  config.local_address[1] = 0x01U;
  config.local_address[15] = 1U;
  config.local_port_host_order = 42422U;
  config.peers = peers;
  config.peer_count = peer_count;
  return config;
}

int main(void) {
  uim_zephyr_udp_ipv6_peer_t peers[2];
  uim_zephyr_udp_ipv6_config_t config;
  uint8_t altered[16];

  memset(peers, 0, sizeof(peers));
  peers[0].locator = UINT64_C(0x55494d0000000002);
  peers[0].address[0] = 0x20U;
  peers[0].address[1] = 0x01U;
  peers[0].address[2] = 0x0dU;
  peers[0].address[15] = 2U;
  peers[0].port_host_order = 42423U;
  peers[1] = peers[0];
  peers[1].locator = UINT64_C(0x55494d0000000003);
  peers[1].address[15] = 3U;
  peers[1].port_host_order = 42424U;
  config = config_for(peers, 2U);

  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == 0);
  assert(uim_zephyr_udp_ipv6_peer_index(peers, 2U, peers[0].locator) == 0);
  assert(uim_zephyr_udp_ipv6_peer_index(peers, 2U, peers[1].locator) == 1);
  assert(uim_zephyr_udp_ipv6_peer_index(peers, 2U, UINT64_C(7)) == -1);
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[0], peers[0].address, peers[0].port_host_order, 0U) == 1);

  memcpy(altered, peers[0].address, sizeof(altered));
  altered[15] ^= 1U;
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[0], altered, peers[0].port_host_order, 0U) == 0);
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[0], peers[0].address,
             (uint16_t)(peers[0].port_host_order + 1U), 0U) == 0);

  /* Zephyr may report the ingress interface id for ::1/global addresses;
   * scope is only a routing discriminator for link-local addresses. */
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[0], peers[0].address, peers[0].port_host_order, 5U) == 1);
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[0], peers[0].address, peers[0].port_host_order, 6U) == 1);

  peers[1].locator = peers[0].locator;
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == -EEXIST);
  peers[1] = peers[0];
  peers[1].locator++;
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == -EADDRINUSE);
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 1U) == -EINVAL);
  peers[1] = peers[0];
  peers[1].locator = UINT64_C(0x55494d0000000003);
  peers[1].address[0] = 0xfeU;
  peers[1].address[1] = 0x80U;
  peers[1].scope_id = 2U;
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == 0);
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[1], peers[1].address, peers[1].port_host_order, 2U) == 1);
  assert(uim_zephyr_udp_ipv6_endpoint_matches(
             &peers[1], peers[1].address, peers[1].port_host_order, 3U) == 0);
  peers[1].scope_id = 0U;
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == -EINVAL);
  peers[1].address[15] = 3U;
  peers[1].port_host_order = 42424U;
  peers[1].locator = config.local_locator;
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == -EINVAL);
  peers[1].locator = UINT64_C(0x55494d0000000003);
  peers[1].port_host_order = 0U;
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == -EINVAL);
  peers[1].port_host_order = 42424U;
  memset(peers[1].address, 0, sizeof(peers[1].address));
  assert(uim_zephyr_udp_ipv6_config_validate(&config, 2U) == -EINVAL);

  puts("zephyr_udp_endpoint: PASS");
  return 0;
}
