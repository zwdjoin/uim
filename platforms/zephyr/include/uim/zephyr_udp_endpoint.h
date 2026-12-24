#ifndef UIM_ZEPHYR_UDP_ENDPOINT_H
#define UIM_ZEPHYR_UDP_ENDPOINT_H

#include <stddef.h>
#include <stdint.h>

/* A Core transport locator is an opaque 64-bit value. It is not an IPv6
 * address, device identity, or authenticated principal. IPv6 endpoint fields
 * are kept separately and compared in full. scope_id is the Zephyr IPv6 zone
 * for link-local addresses; zero is used for loopback/global addresses. */
typedef struct uim_zephyr_udp_ipv6_peer {
  uint64_t locator;
  uint8_t address[16];
  uint16_t port_host_order;
  uint16_t reserved;
  uint32_t scope_id;
} uim_zephyr_udp_ipv6_peer_t;

typedef struct uim_zephyr_udp_ipv6_config {
  uint64_t local_locator;
  uint8_t local_address[16];
  uint16_t local_port_host_order;
  uint16_t reserved;
  uint32_t local_scope_id;
  const uim_zephyr_udp_ipv6_peer_t *peers;
  size_t peer_count;
} uim_zephyr_udp_ipv6_config_t;

/* Returns zero for a valid table. Locators and endpoint tuples must each be
 * unique, and no peer may use the local locator or local endpoint. */
int uim_zephyr_udp_ipv6_config_validate(
    const uim_zephyr_udp_ipv6_config_t *config, size_t peer_capacity);

/* Returns the matching table index, or -1 when the locator is not configured. */
int uim_zephyr_udp_ipv6_peer_index(
    const uim_zephyr_udp_ipv6_peer_t *peers, size_t peer_count,
    uint64_t locator);

/* Exact source endpoint comparison, including all 128 address bits and port.
 * IPv6 scope is compared for link-local addresses, where it is significant;
 * the ingress interface index reported for ::1/global addresses is ignored. */
int uim_zephyr_udp_ipv6_endpoint_matches(
    const uim_zephyr_udp_ipv6_peer_t *peer, const uint8_t address[16],
    uint16_t port_host_order, uint32_t scope_id);

#endif
