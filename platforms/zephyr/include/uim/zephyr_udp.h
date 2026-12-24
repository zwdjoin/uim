#ifndef UIM_ZEPHYR_UDP_H
#define UIM_ZEPHYR_UDP_H

#include <uim/core_messaging.h>
#include <uim/zephyr_clock.h>
#include <uim/zephyr_udp_endpoint.h>
#include <zephyr/kernel.h>

#include <stdint.h>

#if !defined(CONFIG_UIM_ZEPHYR_UDP) || !CONFIG_UIM_ZEPHYR_UDP
#error "Enable CONFIG_UIM_ZEPHYR_UDP to use this adapter"
#endif

/* Current-link locator encoding: bits 0..31 are an IPv4 address in host
 * numeric order (e.g. 0x7f000001 for 127.0.0.1), bits 32..47 are the UDP
 * port, and bits 48..63 must be zero. This is an unauthenticated locator. */
uint64_t uim_zephyr_udp_locator_ipv4(uint32_t ipv4_host_order,
                                     uint16_t port_host_order);
int uim_zephyr_udp_locator_decode(uint64_t locator,
                                  uint32_t *ipv4_host_order,
                                  uint16_t *port_host_order);

typedef struct uim_zephyr_udp_frame {
  uint16_t size;
  uint16_t reserved;
  uint8_t bytes[UIM_CORE_MESSAGE_MAX_FRAME_V1];
} uim_zephyr_udp_frame_t;

typedef struct uim_zephyr_udp_tx_frame {
  uint64_t destination_locator;
  uint16_t size;
  uint16_t reserved;
  uint8_t bytes[UIM_CORE_MESSAGE_MAX_FRAME_V1];
} uim_zephyr_udp_tx_frame_t;

typedef struct uim_zephyr_udp_stats {
  uint32_t received_datagrams;
  uint32_t queued_frames;
  uint32_t receive_queue_full;
  uint32_t oversized_datagrams;
  uint32_t delivered_frames;
  uint32_t rejected_frames;
  uint32_t sent_to_socket;
  uint32_t send_errors;
  uint32_t stale_generation;
  uint32_t wake_errors;
  uint32_t receive_poll_ready;
  uint32_t receive_poll_errors;
  uint32_t receive_errors;
  uint32_t receiver_iterations;
  uint32_t receiver_started;
  uint32_t queued_for_socket;
  uint32_t transmit_queue_full;
  uint32_t unknown_source_locator;
  uint32_t source_endpoint_mismatch;
} uim_zephyr_udp_stats_t;

/* One bounded adapter instance is supported, matching the singleton Zephyr
 * Core Runtime. Allocate this object statically; the RX queue is in-object. */
typedef struct uim_zephyr_udp {
  struct k_msgq receive_queue;
  uim_zephyr_udp_frame_t receive_storage[CONFIG_UIM_ZEPHYR_UDP_RX_QUEUE_CAPACITY];
  struct k_msgq transmit_queue;
  uim_zephyr_udp_tx_frame_t transmit_storage[CONFIG_UIM_ZEPHYR_UDP_RX_QUEUE_CAPACITY];
  struct k_thread receive_thread;
  struct k_spinlock generation_lock;
  int socket_fd;
  int address_family;
  atomic_t active;
  atomic_t stopping;
  uint64_t generation;
  uint64_t local_locator;
  uint8_t local_ipv6_address[16];
  uint16_t local_port_host_order;
  uint32_t local_scope_id;
  size_t peer_count;
  uim_zephyr_udp_ipv6_peer_t peers[CONFIG_UIM_ZEPHYR_UDP_PEER_CAPACITY];
  uint64_t time_domain_id;
  uim_zephyr_clock_t delivery_clock;
  atomic_t received_datagrams;
  atomic_t queued_frames;
  atomic_t receive_queue_full;
  atomic_t oversized_datagrams;
  atomic_t delivered_frames;
  atomic_t rejected_frames;
  atomic_t sent_to_socket;
  atomic_t send_errors;
  atomic_t stale_generation;
  atomic_t wake_errors;
  atomic_t receive_poll_ready;
  atomic_t receive_poll_errors;
  atomic_t receive_errors;
  atomic_t receiver_iterations;
  atomic_t receiver_started;
  atomic_t queued_for_socket;
  atomic_t transmit_queue_full;
  atomic_t unknown_source_locator;
  atomic_t source_endpoint_mismatch;
} uim_zephyr_udp_t;

/* Legacy IPv4 adapter. Its locator continues to encode the IPv4 address and
 * port as before. Receiver processing uses a bounded queue and wakes Owner. */
int uim_zephyr_udp_open(uim_zephyr_udp_t *adapter,
                        uint32_t ipv4_host_order, uint16_t port_host_order);
/* Open IPv6 UDP with an opaque local Core locator and a fixed, validated peer
 * table. Link-local endpoints use scope_id as their Zephyr interface zone. */
int uim_zephyr_udp_open_ipv6(
    uim_zephyr_udp_t *adapter,
    const uim_zephyr_udp_ipv6_config_t *config);
int uim_zephyr_udp_set_time_domain(uim_zephyr_udp_t *adapter,
                                   uint64_t time_domain_id);
int uim_zephyr_udp_bind_generation(uim_zephyr_udp_t *adapter,
                                   uint64_t generation);
/* Must be called after Runtime join. A timeout leaves the socket allocated so
 * close can safely be retried without releasing a live receiver's resources. */
int uim_zephyr_udp_close(uim_zephyr_udp_t *adapter);
uint64_t uim_zephyr_udp_local_locator(const uim_zephyr_udp_t *adapter);

/* Matches uim_zephyr_runtime_config_t.prepare. Configures Core's existing
 * messaging API before Core start, with bounded queues and this locator. */
uim_status_t uim_zephyr_udp_prepare(uim_core_t *core,
                                    uim_core_runtime_t *runtime,
                                    uint64_t generation, void *context);
/* Owner-only callback suitable for transport_service. Calls Core messaging
 * APIs only on the Runtime owner, never on the socket RX thread. */
uint32_t uim_zephyr_udp_service(uim_core_runtime_t *runtime,
                                uint64_t generation, uint32_t work_budget,
                                void *context);
void uim_zephyr_udp_get_stats(const uim_zephyr_udp_t *adapter,
                              uim_zephyr_udp_stats_t *out_stats);

#endif
