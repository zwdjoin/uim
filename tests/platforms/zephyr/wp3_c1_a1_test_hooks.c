#include "wp3_c1_a1_test_hooks.h"

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/atomic.h>

static uim_zephyr_udp_t *watched_adapter;
static atomic_t fail_sends_remaining;
static atomic_t pause_receive_pending;
static atomic_t rx_queue_peak;
static atomic_t tx_queue_peak;
static int injected_errno;

K_SEM_DEFINE(send_failure_seen, 0, 1);
K_SEM_DEFINE(receive_paused, 0, 1);
K_SEM_DEFINE(receive_release, 0, 1);
K_SEM_DEFINE(rx_join_entered, 0, 1);

void wp3_c1_a1_test_watch_adapter(uim_zephyr_udp_t *adapter) {
  watched_adapter = adapter;
  atomic_set(&fail_sends_remaining, 0);
  atomic_set(&pause_receive_pending, 0);
  k_sem_reset(&send_failure_seen);
  k_sem_reset(&receive_paused);
  k_sem_reset(&receive_release);
  k_sem_reset(&rx_join_entered);
}

void wp3_c1_a1_test_fail_sends(int count, int error_number) {
  injected_errno = error_number;
  atomic_set(&fail_sends_remaining, count);
  k_sem_reset(&send_failure_seen);
}

int wp3_c1_a1_test_wait_send_failure(k_timeout_t timeout) {
  return k_sem_take(&send_failure_seen, timeout);
}

void wp3_c1_a1_test_pause_next_receive(void) {
  atomic_set(&pause_receive_pending, 1);
  k_sem_reset(&receive_paused);
  k_sem_reset(&receive_release);
}

int wp3_c1_a1_test_wait_receive_paused(k_timeout_t timeout) {
  return k_sem_take(&receive_paused, timeout);
}

void wp3_c1_a1_test_release_receive(void) { k_sem_give(&receive_release); }

int wp3_c1_a1_test_wait_rx_join(k_timeout_t timeout) {
  return k_sem_take(&rx_join_entered, timeout);
}

static void record_peak(atomic_t *peak, uint32_t current) {
  atomic_val_t previous = atomic_get(peak);
  while ((uint32_t)previous < current &&
         !atomic_cas(peak, previous, (atomic_val_t)current))
    previous = atomic_get(peak);
}

void wp3_c1_a1_test_observe_rx_queue(uim_zephyr_udp_t *adapter) {
  record_peak(&rx_queue_peak,
              (uint32_t)k_msgq_num_used_get(&adapter->receive_queue));
}

void wp3_c1_a1_test_observe_tx_queue(uim_zephyr_udp_t *adapter) {
  record_peak(&tx_queue_peak,
              (uint32_t)k_msgq_num_used_get(&adapter->transmit_queue));
}

void wp3_c1_a1_test_get_queue_peaks(uint32_t *rx_peak, uint32_t *tx_peak) {
  if (rx_peak != NULL) *rx_peak = (uint32_t)atomic_get(&rx_queue_peak);
  if (tx_peak != NULL) *tx_peak = (uint32_t)atomic_get(&tx_queue_peak);
}

ssize_t wp3_c1_a1_test_sendto(uim_zephyr_udp_t *adapter, const void *buf,
                               size_t size, int flags,
                               const struct sockaddr *remote,
                               socklen_t addrlen) {
  atomic_val_t remaining;
  if (watched_adapter == adapter) {
    remaining = atomic_get(&fail_sends_remaining);
    while (remaining > 0 &&
           !atomic_cas(&fail_sends_remaining, remaining, remaining - 1))
      remaining = atomic_get(&fail_sends_remaining);
    if (remaining > 0) {
      errno = injected_errno;
      k_sem_give(&send_failure_seen);
      return -1;
    }
  }
  return zsock_sendto(adapter->socket_fd, buf, size, flags, remote, addrlen);
}

ssize_t wp3_c1_a1_test_recvfrom(uim_zephyr_udp_t *adapter, void *buf,
                                 size_t size, int flags,
                                 struct sockaddr *remote,
                                 socklen_t *addrlen) {
  const ssize_t received = zsock_recvfrom(adapter->socket_fd, buf, size, flags,
                                          remote, addrlen);
  if (received > 0 && watched_adapter == adapter &&
      atomic_cas(&pause_receive_pending, 1, 0)) {
    k_sem_give(&receive_paused);
    (void)k_sem_take(&receive_release, K_FOREVER);
  }
  return received;
}

void wp3_c1_a1_test_note_rx_join(void) { k_sem_give(&rx_join_entered); }
