#include <uim/zephyr_udp.h>

#include <uim/zephyr_runtime.h>

#include <errno.h>
#include <string.h>

#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>

#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
#include "wp3_c1_a1_test_hooks.h"
#endif

K_THREAD_STACK_DEFINE(uim_zephyr_udp_rx_stack,
                      CONFIG_UIM_ZEPHYR_UDP_RX_STACK_SIZE);

static atomic_t udp_stack_in_use;

uint64_t uim_zephyr_udp_locator_ipv4(uint32_t ipv4_host_order,
                                     uint16_t port_host_order) {
  if (ipv4_host_order == 0U || port_host_order == 0U) return 0U;
  return ((uint64_t)port_host_order << 32) | ipv4_host_order;
}

int uim_zephyr_udp_locator_decode(uint64_t locator,
                                  uint32_t *ipv4_host_order,
                                  uint16_t *port_host_order) {
  const uint32_t ipv4 = (uint32_t)locator;
  const uint16_t port = (uint16_t)(locator >> 32);
  if (ipv4_host_order == NULL || port_host_order == NULL ||
      (locator >> 48) != 0U || ipv4 == 0U || port == 0U)
    return -EINVAL;
  *ipv4_host_order = ipv4;
  *port_host_order = port;
  return 0;
}

static uint64_t read_generation(uim_zephyr_udp_t *adapter) {
  uint64_t generation;
  k_spinlock_key_t key = k_spin_lock(&adapter->generation_lock);
  generation = adapter->generation;
  k_spin_unlock(&adapter->generation_lock, key);
  return generation;
}

static void udp_receive_entry(void *arg, void *unused_b, void *unused_c) {
  uim_zephyr_udp_t *adapter = arg;
  struct zsock_pollfd poll_fd;
  uint8_t frame[UIM_CORE_MESSAGE_MAX_FRAME_V1 + 1U];
  (void)unused_b;
  (void)unused_c;
  memset(&poll_fd, 0, sizeof(poll_fd));
  poll_fd.fd = adapter->socket_fd;
  poll_fd.events = ZSOCK_POLLIN;
  atomic_inc(&adapter->receiver_started);
  while (atomic_get(&adapter->stopping) == 0) {
    uim_zephyr_udp_tx_frame_t outgoing;
    atomic_inc(&adapter->receiver_iterations);
    while (k_msgq_get(&adapter->transmit_queue, &outgoing, K_NO_WAIT) == 0) {
      struct sockaddr_in remote;
      uint32_t ipv4;
      uint16_t port;
      if (uim_zephyr_udp_locator_decode(outgoing.destination_locator, &ipv4,
                                        &port) == 0) {
        memset(&remote, 0, sizeof(remote));
        remote.sin_family = AF_INET;
        remote.sin_port = sys_cpu_to_be16(port);
        remote.sin_addr.s_addr = sys_cpu_to_be32(ipv4);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
        const ssize_t sent = wp3_c1_a1_test_sendto(
            adapter, outgoing.bytes, outgoing.size, ZSOCK_MSG_DONTWAIT,
            (const struct sockaddr *)&remote, sizeof(remote));
#else
        const ssize_t sent = zsock_sendto(
            adapter->socket_fd, outgoing.bytes, outgoing.size,
            ZSOCK_MSG_DONTWAIT, (const struct sockaddr *)&remote,
            sizeof(remote));
#endif
        if (sent == outgoing.size) {
          atomic_inc(&adapter->sent_to_socket);
        } else
          atomic_inc(&adapter->send_errors);
      } else {
        atomic_inc(&adapter->send_errors);
      }
      const uint64_t generation = read_generation(adapter);
      if (generation != 0U) (void)uim_zephyr_runtime_wake(generation);
    }
    const int poll_status = zsock_poll(&poll_fd, 1, 100);
    if (atomic_get(&adapter->stopping) != 0) break;
    if (poll_status < 0) {
      atomic_inc(&adapter->receive_poll_errors);
      continue;
    }
    if (poll_status == 0) continue;
    atomic_inc(&adapter->receive_poll_ready);
    if ((poll_fd.revents & ZSOCK_POLLIN) == 0) continue;
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
    const ssize_t received = wp3_c1_a1_test_recvfrom(
        adapter, frame, sizeof(frame), ZSOCK_MSG_DONTWAIT, NULL, NULL);
#else
    const ssize_t received = zsock_recvfrom(adapter->socket_fd, frame,
                                            sizeof(frame), ZSOCK_MSG_DONTWAIT,
                                            NULL, NULL);
#endif
    if (received < 0) {
      atomic_inc(&adapter->receive_errors);
      continue;
    }
    atomic_inc(&adapter->received_datagrams);
    if ((size_t)received > UIM_CORE_MESSAGE_MAX_FRAME_V1) {
      atomic_inc(&adapter->oversized_datagrams);
      continue;
    }
    uim_zephyr_udp_frame_t packet;
    memset(&packet, 0, sizeof(packet));
    packet.size = (uint16_t)received;
    if (received > 0) memcpy(packet.bytes, frame, (size_t)received);
    if (k_msgq_put(&adapter->receive_queue, &packet, K_NO_WAIT) != 0) {
      atomic_inc(&adapter->receive_queue_full);
      continue;
    }
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
    wp3_c1_a1_test_observe_rx_queue(adapter);
#endif
    atomic_inc(&adapter->queued_frames);
    const uint64_t generation = read_generation(adapter);
    if (generation != 0U && uim_zephyr_runtime_wake(generation) != 0)
      atomic_inc(&adapter->wake_errors);
  }
}

int uim_zephyr_udp_open(uim_zephyr_udp_t *adapter,
                        uint32_t ipv4_host_order, uint16_t port_host_order) {
  struct sockaddr_in local;
  int socket_fd;
  int rc;
  if (adapter == NULL ||
      uim_zephyr_udp_locator_ipv4(ipv4_host_order, port_host_order) == 0U)
    return -EINVAL;
  if (!atomic_cas(&udp_stack_in_use, 0, 1)) return -EBUSY;
  memset(adapter, 0, sizeof(*adapter));
  adapter->socket_fd = -1;
  k_msgq_init(&adapter->receive_queue,
              (char *)adapter->receive_storage,
              sizeof(adapter->receive_storage[0]),
              ARRAY_SIZE(adapter->receive_storage));
  k_msgq_init(&adapter->transmit_queue,
              (char *)adapter->transmit_storage,
              sizeof(adapter->transmit_storage[0]),
              ARRAY_SIZE(adapter->transmit_storage));
  socket_fd = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_fd < 0) {
    rc = -errno;
    goto fail;
  }
  memset(&local, 0, sizeof(local));
  local.sin_family = AF_INET;
  local.sin_port = sys_cpu_to_be16(port_host_order);
  local.sin_addr.s_addr = sys_cpu_to_be32(ipv4_host_order);
  if (zsock_bind(socket_fd, (const struct sockaddr *)&local, sizeof(local)) < 0) {
    rc = -errno;
    (void)zsock_close(socket_fd);
    goto fail;
  }
  adapter->socket_fd = socket_fd;
  adapter->local_locator =
      uim_zephyr_udp_locator_ipv4(ipv4_host_order, port_host_order);
  atomic_set(&adapter->active, 1);
  atomic_set(&adapter->stopping, 0);
  if (k_thread_create(&adapter->receive_thread, uim_zephyr_udp_rx_stack,
                      K_THREAD_STACK_SIZEOF(uim_zephyr_udp_rx_stack),
                      udp_receive_entry, adapter, NULL, NULL,
                      K_PRIO_PREEMPT(9), 0, K_NO_WAIT) == NULL) {
    rc = -EAGAIN;
    atomic_set(&adapter->stopping, 1);
    (void)zsock_close(socket_fd);
    adapter->socket_fd = -1;
    goto fail;
  }
  return 0;
fail:
  atomic_set(&adapter->active, 0);
  atomic_set(&udp_stack_in_use, 0);
  return rc;
}

int uim_zephyr_udp_bind_generation(uim_zephyr_udp_t *adapter,
                                   uint64_t generation) {
  k_spinlock_key_t key;
  if (adapter == NULL || atomic_get(&adapter->active) == 0 || generation == 0U)
    return -EINVAL;
  key = k_spin_lock(&adapter->generation_lock);
  adapter->generation = generation;
  k_spin_unlock(&adapter->generation_lock, key);
  return 0;
}

int uim_zephyr_udp_set_time_domain(uim_zephyr_udp_t *adapter,
                                   uint64_t time_domain_id) {
  if (adapter == NULL || atomic_get(&adapter->active) == 0 ||
      time_domain_id == 0U || read_generation(adapter) != 0U)
    return -EINVAL;
  adapter->time_domain_id = time_domain_id;
  memset(&adapter->delivery_clock, 0, sizeof(adapter->delivery_clock));
  return 0;
}

int uim_zephyr_udp_close(uim_zephyr_udp_t *adapter) {
  int rc;
  k_spinlock_key_t key;
  if (adapter == NULL || atomic_get(&adapter->active) == 0) return -EINVAL;
  key = k_spin_lock(&adapter->generation_lock);
  adapter->generation = 0U;
  k_spin_unlock(&adapter->generation_lock, key);
  atomic_set(&adapter->stopping, 1);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  wp3_c1_a1_test_note_rx_join();
#endif
  rc = k_thread_join(&adapter->receive_thread, K_SECONDS(2));
  if (rc != 0) return rc;
  rc = zsock_close(adapter->socket_fd);
  if (rc < 0) return -errno;
  adapter->socket_fd = -1;
  atomic_set(&adapter->active, 0);
  k_msgq_purge(&adapter->receive_queue);
  k_msgq_purge(&adapter->transmit_queue);
  atomic_set(&udp_stack_in_use, 0);
  return 0;
}

uint64_t uim_zephyr_udp_local_locator(const uim_zephyr_udp_t *adapter) {
  if (adapter == NULL || atomic_get(&adapter->active) == 0) return 0U;
  return adapter->local_locator;
}

uim_status_t uim_zephyr_udp_prepare(uim_core_t *core,
                                    uim_core_runtime_t *runtime,
                                    uint64_t generation, void *context) {
  uim_core_messaging_config_v1_t messaging;
  uim_zephyr_udp_t *adapter = context;
  uim_status_t status;
  (void)core;
  if (adapter == NULL || uim_zephyr_udp_local_locator(adapter) == 0U ||
      generation == 0U || adapter->time_domain_id == 0U)
    return UIM_ERR_INVALID_ARGUMENT;
  memset(&messaging, 0, sizeof(messaging));
  messaging.struct_size = (uint32_t)sizeof(messaging);
  messaging.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  messaging.local_address = adapter->local_locator;
  messaging.session_generation = generation;
  messaging.outbound_capacity = 4U;
  messaging.inbound_capacity = 4U;
  messaging.max_payload_bytes = 64U;
  status = uim_core_runtime_messaging_configure(runtime, &messaging);
  if (status != UIM_OK) {
    printk("UIM_ZEPHYR_UDP_PREPARE_FAIL messaging=%d\n", (int)status);
    return status;
  }
  if (uim_zephyr_udp_bind_generation(adapter, generation) != 0)
    return UIM_ERR_INVALID_STATE;
  return UIM_OK;
}

uint32_t uim_zephyr_udp_service(uim_core_runtime_t *runtime,
                                uint64_t generation, uint32_t work_budget,
                                void *context) {
  uim_zephyr_udp_t *adapter = context;
  uint32_t handled = 0U;
  if (runtime == NULL || adapter == NULL || work_budget == 0U ||
      atomic_get(&adapter->active) == 0 ||
      atomic_get(&adapter->stopping) != 0)
    return 0U;
  if (read_generation(adapter) != generation) {
    atomic_inc(&adapter->stale_generation);
    return 0U;
  }
  while (handled < work_budget) {
    uim_zephyr_udp_frame_t packet;
    uim_time_point_v1_t received_at;
    if (k_msgq_get(&adapter->receive_queue, &packet, K_NO_WAIT) != 0) break;
    memset(&received_at, 0, sizeof(received_at));
    received_at.struct_size = (uint32_t)sizeof(received_at);
    received_at.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    received_at.time_domain_id = adapter->time_domain_id;
    received_at.epoch_id = generation;
    if (!uim_zephyr_clock_observe(&adapter->delivery_clock,
                                  k_uptime_get_32(), generation,
                                  &received_at.nanoseconds)) {
      atomic_inc(&adapter->rejected_frames);
      handled++;
      continue;
    }
    if (uim_core_runtime_message_deliver_at(runtime, packet.bytes, packet.size,
                                            &received_at) == UIM_OK)
      atomic_inc(&adapter->delivered_frames);
    else
      atomic_inc(&adapter->rejected_frames);
    handled++;
  }
  while (handled < work_budget) {
    uim_core_message_view_v1_t view;
    uim_core_message_id_v1_t id;
    uint8_t frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
    uim_zephyr_udp_tx_frame_t outgoing;
    uint64_t required = 0U;
    uint32_t ipv4;
    uint16_t port;
    uim_status_t status;
    memset(&view, 0, sizeof(view));
    view.struct_size = (uint32_t)sizeof(view);
    view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
    status = uim_core_runtime_message_outbound_peek(
        runtime, &view, frame, sizeof(frame), &required);
    if (status == UIM_CORE_RUNTIME_ERR_EMPTY) break;
    if (status != UIM_OK || required > sizeof(frame) ||
        uim_zephyr_udp_locator_decode(view.destination_address, &ipv4,
                                      &port) != 0) {
      atomic_inc(&adapter->send_errors);
      break;
    }
    memset(&outgoing, 0, sizeof(outgoing));
    outgoing.destination_locator = view.destination_address;
    outgoing.size = (uint16_t)required;
    memcpy(outgoing.bytes, frame, (size_t)required);
    if (k_msgq_put(&adapter->transmit_queue, &outgoing, K_NO_WAIT) != 0) {
      atomic_inc(&adapter->transmit_queue_full);
      break;
    }
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
    wp3_c1_a1_test_observe_tx_queue(adapter);
#endif
    id.source_address = view.source_address;
    id.session_generation = view.session_generation;
    id.sequence = view.sequence;
    id.reserved = 0U;
    if (uim_core_runtime_message_outbound_consume(runtime, &id) != UIM_OK) {
      atomic_inc(&adapter->send_errors);
      break;
    }
    atomic_inc(&adapter->queued_for_socket);
    handled++;
  }
  return handled;
}

void uim_zephyr_udp_get_stats(const uim_zephyr_udp_t *adapter,
                              uim_zephyr_udp_stats_t *out_stats) {
  if (adapter == NULL || out_stats == NULL) return;
  out_stats->received_datagrams = (uint32_t)atomic_get(&adapter->received_datagrams);
  out_stats->queued_frames = (uint32_t)atomic_get(&adapter->queued_frames);
  out_stats->receive_queue_full = (uint32_t)atomic_get(&adapter->receive_queue_full);
  out_stats->oversized_datagrams = (uint32_t)atomic_get(&adapter->oversized_datagrams);
  out_stats->delivered_frames = (uint32_t)atomic_get(&adapter->delivered_frames);
  out_stats->rejected_frames = (uint32_t)atomic_get(&adapter->rejected_frames);
  out_stats->sent_to_socket = (uint32_t)atomic_get(&adapter->sent_to_socket);
  out_stats->send_errors = (uint32_t)atomic_get(&adapter->send_errors);
  out_stats->stale_generation = (uint32_t)atomic_get(&adapter->stale_generation);
  out_stats->wake_errors = (uint32_t)atomic_get(&adapter->wake_errors);
  out_stats->receive_poll_ready =
      (uint32_t)atomic_get(&adapter->receive_poll_ready);
  out_stats->receive_poll_errors =
      (uint32_t)atomic_get(&adapter->receive_poll_errors);
  out_stats->receive_errors = (uint32_t)atomic_get(&adapter->receive_errors);
  out_stats->receiver_iterations =
      (uint32_t)atomic_get(&adapter->receiver_iterations);
  out_stats->receiver_started = (uint32_t)atomic_get(&adapter->receiver_started);
  out_stats->queued_for_socket =
      (uint32_t)atomic_get(&adapter->queued_for_socket);
  out_stats->transmit_queue_full =
      (uint32_t)atomic_get(&adapter->transmit_queue_full);
}
