#ifndef UIM_WP3_C1_A1_TEST_HOOKS_H
#define UIM_WP3_C1_A1_TEST_HOOKS_H

#include <uim/zephyr_udp.h>
#include <zephyr/net/socket.h>

ssize_t wp3_c1_a1_test_sendto(uim_zephyr_udp_t *adapter, const void *buf, size_t size, int flags, const struct sockaddr *remote, socklen_t addrlen);
ssize_t wp3_c1_a1_test_recvfrom(uim_zephyr_udp_t *adapter, void *buf, size_t size, int flags, struct sockaddr *remote, socklen_t *addrlen);
void wp3_c1_a1_test_watch_adapter(uim_zephyr_udp_t *adapter);
void wp3_c1_a1_test_fail_sends(int count, int error_number);
int wp3_c1_a1_test_wait_send_failure(k_timeout_t timeout);
void wp3_c1_a1_test_pause_next_receive(void);
int wp3_c1_a1_test_wait_receive_paused(k_timeout_t timeout);
void wp3_c1_a1_test_release_receive(void);
int wp3_c1_a1_test_wait_rx_join(k_timeout_t timeout);
void wp3_c1_a1_test_note_rx_join(void);
void wp3_c1_a1_test_get_queue_peaks(uint32_t *rx_peak, uint32_t *tx_peak);
void wp3_c1_a1_test_observe_rx_queue(uim_zephyr_udp_t *adapter);
void wp3_c1_a1_test_observe_tx_queue(uim_zephyr_udp_t *adapter);
void wp3_c1_a3_test_network_snapshot(const char *phase);

#endif
