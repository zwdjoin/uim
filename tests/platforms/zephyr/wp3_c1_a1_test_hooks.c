#include "wp3_c1_a1_test_hooks.h"

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/net_pkt.h>
#include <zephyr/net/buf.h>
#include <zephyr/sys/mem_stats.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

static uim_zephyr_udp_t *watched_adapter;
static atomic_t fail_sends_remaining;
static atomic_t pause_receive_pending;
static atomic_t rx_queue_peak;
static atomic_t tx_queue_peak;
static int injected_errno;
void wp3_c1_a3_test_network_snapshot(const char *phase) {
  struct k_mem_slab *rx_pkt = NULL;
  struct k_mem_slab *tx_pkt = NULL;
  struct net_buf_pool *rx_data = NULL;
  struct net_buf_pool *tx_data = NULL;
  struct sys_memory_stats rx = {0};
  struct sys_memory_stats tx = {0};
  if (phase == NULL) phase = "unknown";
  net_pkt_get_info(&rx_pkt, &tx_pkt, &rx_data, &tx_data);
  if (rx_data != NULL && phase[0] == 'b') {
    const int before = (int)atomic_get(&rx_data->live_count);
    struct net_buf *probe = net_buf_alloc(rx_data, K_NO_WAIT);
    const int allocated = (int)atomic_get(&rx_data->live_count);
    const uint8_t ref_before = probe != NULL ? probe->ref : 0U;
    const uint8_t id = probe != NULL ? probe->pool_id : 0U;
    const bool same_pool = probe != NULL && net_buf_pool_get(id) == rx_data;
    if (probe != NULL) net_buf_unref(probe);
    printk("UIM_RESOURCE_POOL_COUNTER_SMOKE before=%d allocated=%d released=%d ref=%u pool_id=%u same_pool=%u\n",
           before, allocated, (int)atomic_get(&rx_data->live_count), ref_before, id, same_pool);
  }
  if (rx_pkt != NULL && k_mem_slab_runtime_stats_get(rx_pkt, &rx) != 0)
    rx_pkt = NULL;
  if (tx_pkt != NULL && k_mem_slab_runtime_stats_get(tx_pkt, &tx) != 0)
    tx_pkt = NULL;
  if (rx_data != NULL && tx_data != NULL) {
    const uint32_t rx_available = (uint32_t)atomic_get(&rx_data->avail_count);
    const uint32_t tx_available = (uint32_t)atomic_get(&tx_data->avail_count);
    printk("UIM_RESOURCE_NET phase=%s rx_pkt_current=%zu rx_pkt_peak=%zu rx_pkt_capacity=%u tx_pkt_current=%zu tx_pkt_peak=%zu tx_pkt_capacity=%u rx_data_pool=%s rx_data_capacity=%u rx_data_available=%u rx_data_live=%d rx_data_peak_used=%d tx_data_pool=%s tx_data_capacity=%u tx_data_available=%u tx_data_live=%d tx_data_peak_used=%d\n",
           phase, rx.allocated_bytes, rx.max_allocated_bytes,
           rx_pkt != NULL ? rx_pkt->info.num_blocks : 0U,
           tx.allocated_bytes, tx.max_allocated_bytes,
           tx_pkt != NULL ? tx_pkt->info.num_blocks : 0U, rx_data->name,
           rx_data->buf_count, rx_available,
           (int)atomic_get(&rx_data->live_count),
           (int)atomic_get(&rx_data->max_used_count), tx_data->name,
           tx_data->buf_count, tx_available,
           (int)atomic_get(&tx_data->live_count),
           (int)atomic_get(&tx_data->max_used_count));
  } else {
    printk("UIM_RESOURCE_NET phase=%s status=UNKNOWN reason=network_pool_usage_unavailable\n",
           phase);
  }
}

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
  const ssize_t result =
      zsock_sendto(adapter->socket_fd, buf, size, flags, remote, addrlen);
  wp3_c1_a3_test_network_snapshot("adapter_sendto");
  return result;
}

ssize_t wp3_c1_a1_test_recvfrom(uim_zephyr_udp_t *adapter, void *buf,
                                 size_t size, int flags,
                                 struct sockaddr *remote,
                                 socklen_t *addrlen) {
  const ssize_t received = zsock_recvfrom(adapter->socket_fd, buf, size, flags,
                                          remote, addrlen);
  wp3_c1_a3_test_network_snapshot("adapter_recvfrom");
  if (received > 0 && watched_adapter == adapter &&
      atomic_cas(&pause_receive_pending, 1, 0)) {
    k_sem_give(&receive_paused);
    (void)k_sem_take(&receive_release, K_FOREVER);
  }
  return received;
}

void wp3_c1_a1_test_note_rx_join(void) { k_sem_give(&rx_join_entered); }
