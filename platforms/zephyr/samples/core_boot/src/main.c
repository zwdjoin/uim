#include "uim/core_runtime.h"
#include "uim/core_messaging.h"
#include <uim/zephyr_pool.h>
#include <uim/zephyr_runtime.h>
#include <uim/zephyr_clock.h>
#include <uim/zephyr_udp.h>

#include <string.h>
#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
#include "wp3_c1_a1_test_hooks.h"
#include <zephyr/debug/thread_analyzer.h>
#endif

static uint8_t uim_core_region[CONFIG_UIM_CORE_HEAP_SIZE]
    __aligned(16) __attribute__((section(".noinit.uim_core_pool")));
static uim_zephyr_pool_t uim_core_pool;
static uim_zephyr_pool_record_t
    uim_core_records[CONFIG_UIM_CORE_POOL_MAX_ALLOCS];
static uint64_t owner_generation;
static uint64_t owner_now_ns;
static uim_zephyr_clock_t sample_clock;
static unsigned int completed_count;
static uint64_t previous_generation;
static uim_operation_id_v1_t previous_operation;
static uim_periodic_source_id_v1_t wake_sources[2];
static uim_zephyr_runtime_stats_t last_runtime_stats;
static uim_zephyr_runtime_stats_t total_runtime_stats;
static uim_core_runtime_t *owner_runtime;
static k_tid_t transport_owner_thread;
static atomic_t transport_dispatch_count;
static atomic_t transport_wrong_thread;
static atomic_t transport_wrong_runtime;
static atomic_t transport_wrong_budget;
static atomic_t transport_expected;
static atomic_t transport_processed;
static atomic_t transport_rejected;
static atomic_t transport_producers_done;
static atomic_t transport_producer_wakes;
static atomic_t transport_producer_wake_errors;
static atomic_t provider_completions_done;
static atomic_t udp_loopback_done;
static atomic_t udp_loopback_failed;
static int udp_peer_socket = -1;
static struct k_thread udp_peer_thread;
K_THREAD_STACK_DEFINE(udp_peer_stack, 8192U);
#if defined(CONFIG_UIM_ZEPHYR_UDP_IPV6) && CONFIG_UIM_ZEPHYR_UDP_IPV6
static uim_zephyr_udp_t udp_adapter_ipv6;
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
#define UIM_IPV6_PEER_COUNT 2U
#else
#define UIM_IPV6_PEER_COUNT 1U
#endif
static int udp_peer_socket_ipv6[UIM_IPV6_PEER_COUNT] = {-1};
static struct k_thread udp_peer_thread_ipv6[UIM_IPV6_PEER_COUNT];
K_THREAD_STACK_DEFINE(udp_peer_stack_ipv6_0, 8192U);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
K_THREAD_STACK_DEFINE(udp_peer_stack_ipv6_1, 8192U);
#endif
static atomic_t udp_peer_ipv6_stopping;
static atomic_t udp_peer_ipv6_frames[UIM_IPV6_PEER_COUNT];
static atomic_t udp_ipv6_e2e_index;
static atomic_t udp_ipv6_e2e_done;
static atomic_t udp_ipv6_e2e_failed;
#define UIM_IPV6_LOCAL_LOCATOR UINT64_C(0x55494d0000000001)
#define UIM_IPV6_PEER_LOCATOR UINT64_C(0x55494d0000000002)
#define UIM_IPV6_PEER2_LOCATOR UINT64_C(0x55494d0000000003)
#define UIM_IPV6_LOCAL_PORT UINT16_C(42422)
#define UIM_IPV6_PEER_PORT UINT16_C(42423)
#define UIM_IPV6_PEER2_PORT UINT16_C(42425)
#define UIM_IPV6_ROGUE_PORT UINT16_C(42424)
static const uint16_t udp_ipv6_payload_sizes[] = {0U, 456U, 1024U, 1024U,
                                                  1024U};
static const uim_zephyr_udp_ipv6_peer_t udp_ipv6_peers[UIM_IPV6_PEER_COUNT] = {
    {
    .locator = UIM_IPV6_PEER_LOCATOR,
    .address = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
                0U, 1U},
    .port_host_order = UIM_IPV6_PEER_PORT,
    .scope_id = 0U},
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
    {
    .locator = UIM_IPV6_PEER2_LOCATOR,
    .address = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
                0U, 1U},
    .port_host_order = UIM_IPV6_PEER2_PORT,
    .scope_id = 0U}
#endif
};
#endif
static atomic_t udp_peer_stopping;
static atomic_t udp_peer_received;
static atomic_t udp_peer_reply_sent;
static uim_zephyr_udp_t udp_adapter;
static uim_zephyr_udp_t udp_queue_probe;
static uim_core_message_id_v1_t udp_message_id;
static void owner_stopped(uim_status_t status, void *context);
static uim_status_t udp_peer_core_reply(
    const uint8_t *frame, size_t frame_size, int socket_fd,
    const struct sockaddr_storage *remote, socklen_t remote_size,
    uint64_t local_locator, uint16_t reply_type, int echo_payload);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
static atomic_t udp_failure_outbox_empty;
static atomic_t udp_resource_capture;
static size_t resource_owner_stack_size;
static size_t resource_owner_stack_used;
static int resource_owner_stack_status;
static char resource_owner_name[24];
static char resource_udp_rx_name[24];
static uint32_t resource_udp_rx_matches;
static int resource_stack_match_active;
static size_t resource_udp_rx_stack_size;
static size_t resource_udp_rx_stack_used;
static size_t resource_net_rx_stack_size;
static size_t resource_net_rx_stack_used;
static size_t resource_peer0_stack_size;
static size_t resource_peer0_stack_used;
static size_t resource_peer1_stack_size;
static size_t resource_peer1_stack_used;
static uint32_t resource_net_rx_matches;
static uint32_t resource_peer0_matches;
static uint32_t resource_peer1_matches;
static void resource_stack_callback(struct thread_analyzer_info *info);
static struct k_thread udp_test_close_thread;
K_THREAD_STACK_DEFINE(udp_test_close_stack, 1536U);
static int udp_test_close_result;
K_SEM_DEFINE(udp_failure_outbox_seen, 0, 1);
K_SEM_DEFINE(udp_test_close_done, 0, 1);
K_SEM_DEFINE(udp_generation_started, 0, 1);
K_SEM_DEFINE(udp_generation_checked, 0, 1);
static atomic_t udp_generation_check_failed;
#endif
#define UIM_IPV6_PEER_CORE_HEAP_SIZE (CONFIG_UIM_CORE_HEAP_SIZE * 2U)
static uint8_t udp_peer_core_region[UIM_IPV6_PEER_CORE_HEAP_SIZE]
    __aligned(16) __attribute__((section(".noinit.uim_peer_core_pool")));
static uim_zephyr_pool_t udp_peer_core_pool;
static uim_zephyr_pool_record_t
    udp_peer_core_records[CONFIG_UIM_CORE_POOL_MAX_ALLOCS];

typedef struct transport_producer_context {
  uint64_t generation;
  uint32_t first_value;
} transport_producer_context_t;

K_MSGQ_DEFINE(transport_test_queue, sizeof(uint32_t), 8U, 4U);
K_THREAD_STACK_DEFINE(transport_producer_stack_a, 1024U);
K_THREAD_STACK_DEFINE(transport_producer_stack_b, 1024U);
static struct k_thread transport_producer_thread_a;
static struct k_thread transport_producer_thread_b;
static transport_producer_context_t transport_producer_a;
static transport_producer_context_t transport_producer_b;

static void *core_allocate(void *context, size_t size, size_t alignment) {
  return uim_zephyr_pool_alloc((uim_zephyr_pool_t *)context, size, alignment);
}

static void core_deallocate(void *context, void *ptr, size_t size,
                            size_t alignment) {
  (void)uim_zephyr_pool_free((uim_zephyr_pool_t *)context, ptr, size, alignment);
}

static void owner_started(uim_core_t *core, uim_core_runtime_t *runtime,
                          uint64_t generation, void *context) {
  uim_operation_id_v1_t operation;
  uim_operation_id_v1_t cancel_operation;
  uim_operation_id_v1_t timeout_operation;
  uim_operation_id_v1_t delayed_operation;
  uim_status_t status;
  (void)context;
  owner_generation = generation;
  owner_runtime = runtime;
  transport_owner_thread = k_current_get();
  memset(&sample_clock, 0, sizeof(sample_clock));
  if (!uim_zephyr_clock_observe(&sample_clock, k_uptime_get_32(), generation,
                                &owner_now_ns)) {
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  completed_count = 0U;
  if (previous_generation == 0U) {
    uim_operation_id_v1_t stale = {{UINT64_C(0x1234), UINT64_C(0x5678)}};
    for (unsigned int i = 0U; i < CONFIG_UIM_ZEPHYR_EVENT_CAPACITY; ++i) {
      if (uim_zephyr_runtime_provider_complete(
              generation + 1U, &stale, UIM_PROVIDER_OUTCOME_SUCCESS,
              0U, NULL, 0U) != 0) {
        (void)uim_zephyr_runtime_request_stop();
        return;
      }
    }
    if (uim_zephyr_runtime_provider_complete(
            generation + 1U, &stale, UIM_PROVIDER_OUTCOME_SUCCESS,
            0U, NULL, 0U) != -ENOSPC) {
      (void)uim_zephyr_runtime_request_stop();
      return;
    }
  }
  if (previous_generation != 0U &&
      uim_zephyr_runtime_provider_complete(
          previous_generation, &previous_operation,
          UIM_PROVIDER_OUTCOME_SUCCESS, 0U, "late", 4U) != 0) {
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "ping", 4U,
                                             &operation);
  if (status == UIM_OK && previous_generation == 0U)
    previous_operation = operation;
  if (status == UIM_OK)
    status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "cancel", 6U,
                                               &cancel_operation);
  if (status == UIM_OK)
    status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "timeout", 7U,
                                               &timeout_operation);
  if (status == UIM_OK)
    status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "delay", 5U,
                                               &delayed_operation);
  if (status != UIM_OK) {
    printk("UIM_ZEPHYR_FAIL operation_submit=%d\n", (int)status);
    (void)uim_zephyr_runtime_request_stop();
  } else {
    printk("UIM_ZEPHYR_START generation=%llu core=%p\n",
           (unsigned long long)generation, (void *)core);
  }
}

static uint32_t transport_service(uim_core_runtime_t *runtime,
                                  uint64_t generation,
                                  uint32_t work_budget, void *context) {
  uint32_t processed = 0U;
  uint32_t item;
  (void)context;
  if (k_current_get() != transport_owner_thread)
    atomic_set(&transport_wrong_thread, 1);
  if (runtime != owner_runtime || generation != owner_generation)
    atomic_set(&transport_wrong_runtime, 1);
  if (work_budget != 3U) atomic_set(&transport_wrong_budget, 1);
  atomic_inc(&transport_dispatch_count);
  while (processed < work_budget &&
         k_msgq_get(&transport_test_queue, &item, K_NO_WAIT) == 0) {
    (void)item;
    processed++;
    atomic_inc(&transport_processed);
  }
  return processed;
}

static void udp_loopback_started(uim_core_t *core, uim_core_runtime_t *runtime,
                                 uint64_t generation, void *context) {
  const uint64_t peer = uim_zephyr_udp_locator_ipv4(UINT32_C(0x7f000001),
                                                    42423U);
  const uim_status_t status = uim_core_runtime_message_send(
      runtime, peer, 77U, "loopback", 8U, &udp_message_id);
  (void)core;
  owner_generation = generation;
  owner_runtime = runtime;
  if (uim_zephyr_udp_local_locator(context) == 0U || peer == 0U ||
      status != UIM_OK) {
    atomic_set(&udp_loopback_failed, 1);
    (void)uim_zephyr_runtime_request_stop();
  }
}

static uint32_t udp_loopback_service(uim_core_runtime_t *runtime,
                                     uint64_t generation,
                                     uint32_t work_budget, void *context) {
  const uint32_t handled = uim_zephyr_udp_service(
      runtime, generation, work_budget, context);
  uim_core_message_view_v1_t view;
  uint8_t payload[64];
  uint64_t required = 0U;
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  const uim_status_t receive_status = uim_core_runtime_message_receive(
      runtime, &view, payload, sizeof(payload), &required);
  if (receive_status == UIM_OK) {
    if (view.message_type != 78U ||
        view.source_address != uim_zephyr_udp_locator_ipv4(
                                   UINT32_C(0x7f000001), 42423U) ||
        required != 9U || memcmp(payload, "udp-reply", 9U) != 0) {
      atomic_set(&udp_loopback_failed, 1);
      (void)uim_zephyr_runtime_request_stop();
    } else {
      printk("UIM_ZEPHYR_UDP_CORE_RX type=%u bytes=%llu\n",
             (unsigned int)view.message_type,
             (unsigned long long)required);
      atomic_set(&udp_loopback_done, 1);
      (void)uim_zephyr_runtime_request_stop();
    }
  } else if (receive_status != UIM_CORE_RUNTIME_ERR_EMPTY) {
    atomic_set(&udp_loopback_failed, 1);
    (void)uim_zephyr_runtime_request_stop();
  }
  return handled;
}

#if defined(CONFIG_UIM_ZEPHYR_UDP_IPV6) && CONFIG_UIM_ZEPHYR_UDP_IPV6
static void udp_ipv6_send_next(uim_core_runtime_t *runtime,
                               uim_zephyr_udp_t *adapter, uint32_t index) {
  uint8_t payload[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  const uint16_t size = udp_ipv6_payload_sizes[index];
  const uint64_t destination =
      udp_ipv6_peers[index % UIM_IPV6_PEER_COUNT].locator;
  for (uint16_t i = 0U; i < size; ++i)
    payload[i] = (uint8_t)((i * 31U + index * 17U) & 0xffU);
  if (uim_core_runtime_message_send(runtime, destination, 90U,
                                    payload, size, &udp_message_id) != UIM_OK) {
    atomic_set(&udp_ipv6_e2e_failed, 1);
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  printk("UIM_IPV6_E2E_LOCAL_CORE_TX index=%u payload_bytes=%u frame_bytes=%u\n",
         index, size,
         (unsigned int)(size + UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1));
}

static void udp_ipv6_started(uim_core_t *core, uim_core_runtime_t *runtime,
                             uint64_t generation, void *context) {
  (void)core;
  owner_generation = generation;
  owner_runtime = runtime;
  atomic_set(&udp_ipv6_e2e_index, 0);
  if (uim_zephyr_udp_local_locator(context) != UIM_IPV6_LOCAL_LOCATOR) {
    atomic_set(&udp_ipv6_e2e_failed, 1);
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  udp_ipv6_send_next(runtime, context, 0U);
}

static uint32_t udp_ipv6_service(uim_core_runtime_t *runtime,
                                 uint64_t generation, uint32_t work_budget,
                                 void *context) {
  uim_zephyr_udp_t *adapter = context;
  const uint32_t handled =
      uim_zephyr_udp_service(runtime, generation, work_budget, adapter);
  uim_core_message_view_v1_t view;
  uint8_t payload[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  uint64_t required = 0U;
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  const uim_status_t receive_status = uim_core_runtime_message_receive(
      runtime, &view, payload, sizeof(payload), &required);
  if (receive_status == UIM_OK) {
    const uint32_t index = (uint32_t)atomic_get(&udp_ipv6_e2e_index);
    const uint16_t expected_size = udp_ipv6_payload_sizes[index];
    int valid = view.message_type == 91U &&
                view.source_address ==
                    udp_ipv6_peers[index % UIM_IPV6_PEER_COUNT].locator &&
                required == expected_size;
    for (uint16_t i = 0U; valid && i < expected_size; ++i)
      valid = payload[i] == (uint8_t)((i * 31U + index * 17U) & 0xffU);
    if (!valid) {
      atomic_set(&udp_ipv6_e2e_failed, 1);
      (void)uim_zephyr_runtime_request_stop();
    } else {
      printk("UIM_IPV6_E2E_CORE_RX index=%u payload_bytes=%llu frame_bytes=%llu\n",
             index, (unsigned long long)required,
             (unsigned long long)(required +
                                  UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1));
      if (index + 1U == ARRAY_SIZE(udp_ipv6_payload_sizes)) {
        atomic_set(&udp_ipv6_e2e_done, 1);
        (void)uim_zephyr_runtime_request_stop();
      } else {
        atomic_set(&udp_ipv6_e2e_index, (atomic_val_t)(index + 1U));
        udp_ipv6_send_next(runtime, adapter, index + 1U);
      }
    }
  } else if (receive_status != UIM_CORE_RUNTIME_ERR_EMPTY) {
    atomic_set(&udp_ipv6_e2e_failed, 1);
    (void)uim_zephyr_runtime_request_stop();
  }
  return handled;
}

static void udp_ipv6_peer_entry(void *arg, void *unused_b, void *unused_c) {
  const unsigned int peer_index = (unsigned int)(uintptr_t)arg;
  const int socket_fd = udp_peer_socket_ipv6[peer_index];
  struct zsock_pollfd poll_fd;
  uint8_t frame[UIM_CORE_MESSAGE_MAX_FRAME_V1 + 1U];
  (void)unused_b;
  (void)unused_c;
  memset(&poll_fd, 0, sizeof(poll_fd));
  poll_fd.fd = socket_fd;
  poll_fd.events = ZSOCK_POLLIN;
  while (atomic_get(&udp_peer_ipv6_stopping) == 0) {
    struct sockaddr_storage source;
    socklen_t source_size = sizeof(source);
    const int ready = zsock_poll(&poll_fd, 1, 100);
    if (atomic_get(&udp_peer_ipv6_stopping) != 0) break;
    if (ready <= 0 || (poll_fd.revents & ZSOCK_POLLIN) == 0) continue;
    const ssize_t received = zsock_recvfrom(
        socket_fd, frame, sizeof(frame), ZSOCK_MSG_DONTWAIT,
        (struct sockaddr *)&source, &source_size);
    if (received <= 0 || (size_t)received > UIM_CORE_MESSAGE_MAX_FRAME_V1)
      continue;
    uint64_t logical_peer = 0U;
    for (size_t i = 0U; i < 8U; ++i)
      logical_peer = (logical_peer << 8U) | frame[24U + i];
    unsigned int logical_index = UIM_IPV6_PEER_COUNT;
    for (unsigned int i = 0U; i < UIM_IPV6_PEER_COUNT; ++i) {
      if (udp_ipv6_peers[i].locator == logical_peer) {
        logical_index = i;
        break;
      }
    }
    if (logical_index != peer_index ||
        logical_index >= UIM_IPV6_PEER_COUNT) {
      atomic_set(&udp_ipv6_e2e_failed, 1);
      (void)uim_zephyr_runtime_request_stop();
      continue;
    }
    atomic_inc(&udp_peer_ipv6_frames[logical_index]);
    const uim_status_t status = udp_peer_core_reply(
        frame, (size_t)received, socket_fd, &source, source_size,
        logical_peer, 91U, 1);
    if (status != UIM_OK) {
      printk("UIM_IPV6_E2E_PEER_CORE_FAIL status=%d\n", (int)status);
      atomic_set(&udp_ipv6_e2e_failed, 1);
      (void)uim_zephyr_runtime_request_stop();
    }
  }
}

static int udp_ipv6_peer_stop(void);

static int udp_ipv6_peer_start(void) {
  atomic_clear(&udp_peer_ipv6_stopping);
  for (unsigned int i = 0U; i < UIM_IPV6_PEER_COUNT; ++i) {
    struct sockaddr_in6 local;
    k_thread_stack_t *stack = udp_peer_stack_ipv6_0;
    size_t stack_size = K_THREAD_STACK_SIZEOF(udp_peer_stack_ipv6_0);
    udp_peer_socket_ipv6[i] =
        zsock_socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (udp_peer_socket_ipv6[i] < 0) {
      const int rc = -errno;
      (void)udp_ipv6_peer_stop();
      return rc;
    }
    memset(&local, 0, sizeof(local));
    local.sin6_family = AF_INET6;
    local.sin6_port = sys_cpu_to_be16(udp_ipv6_peers[i].port_host_order);
    memcpy(local.sin6_addr.s6_addr, udp_ipv6_peers[i].address, 16U);
    if (zsock_bind(udp_peer_socket_ipv6[i], (const struct sockaddr *)&local,
                   sizeof(local)) < 0) {
      const int rc = -errno;
      (void)zsock_close(udp_peer_socket_ipv6[i]);
      udp_peer_socket_ipv6[i] = -1;
      (void)udp_ipv6_peer_stop();
      return rc;
    }
    atomic_clear(&udp_peer_ipv6_frames[i]);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
    if (i == 1U) {
      stack = udp_peer_stack_ipv6_1;
      stack_size = K_THREAD_STACK_SIZEOF(udp_peer_stack_ipv6_1);
    }
#endif
    if (k_thread_create(&udp_peer_thread_ipv6[i], stack, stack_size,
                        udp_ipv6_peer_entry, (void *)(uintptr_t)i, NULL, NULL,
                        K_PRIO_PREEMPT(9), 0, K_NO_WAIT) == NULL) {
      (void)zsock_close(udp_peer_socket_ipv6[i]);
      udp_peer_socket_ipv6[i] = -1;
      (void)udp_ipv6_peer_stop();
      return -EAGAIN;
    }
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
    if (i == 0U)
      (void)k_thread_name_set(&udp_peer_thread_ipv6[i], "uim_ipv6_peer0");
    else
      (void)k_thread_name_set(&udp_peer_thread_ipv6[i], "uim_ipv6_peer1");
#endif
  }
  return 0;
}

static int udp_ipv6_peer_stop(void) {
  atomic_set(&udp_peer_ipv6_stopping, 1);
  for (unsigned int i = 0U; i < UIM_IPV6_PEER_COUNT; ++i) {
    if (udp_peer_socket_ipv6[i] < 0) continue;
    const int rc = k_thread_join(&udp_peer_thread_ipv6[i], K_SECONDS(2));
    if (rc != 0) return rc;
    if (zsock_close(udp_peer_socket_ipv6[i]) < 0) return -errno;
    udp_peer_socket_ipv6[i] = -1;
  }
  return 0;
}

static int exercise_ipv6_endpoint_rejection(void) {
  uint8_t frame[UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1];
  struct sockaddr_in6 remote;
  uim_zephyr_udp_stats_t stats;
  int sender;
  memset(frame, 0, sizeof(frame));
  memcpy(frame, "UIM1", 4U);
  frame[5] = UIM_CORE_MESSAGE_WIRE_VERSION_1;
  frame[7] = UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1;
  for (size_t i = 0U; i < 8U; ++i)
    frame[16U + i] = (uint8_t)(UIM_IPV6_PEER_LOCATOR >> (56U - i * 8U));
  sender = zsock_socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
  if (sender < 0) return 0;
  memset(&remote, 0, sizeof(remote));
  remote.sin6_family = AF_INET6;
  remote.sin6_port = sys_cpu_to_be16(UIM_IPV6_LOCAL_PORT);
  remote.sin6_addr.s6_addr[15] = 1U;
  if (zsock_sendto(sender, frame, sizeof(frame), 0,
                   (const struct sockaddr *)&remote, sizeof(remote)) !=
      (ssize_t)sizeof(frame)) {
    (void)zsock_close(sender);
    return 0;
  }
  (void)zsock_close(sender);
  for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
    uim_zephyr_udp_get_stats(&udp_adapter_ipv6, &stats);
    if (stats.source_endpoint_mismatch != 0U) break;
    k_sleep(K_MSEC(1));
  }
  uim_zephyr_udp_get_stats(&udp_adapter_ipv6, &stats);
  if (stats.source_endpoint_mismatch != 1U ||
      k_msgq_num_used_get(&udp_adapter_ipv6.receive_queue) != 0U)
    return 0;
  printk("UIM_IPV6_ENDPOINT_REJECT_OK mismatch=%u queued=%u\n",
         stats.source_endpoint_mismatch,
         (unsigned int)k_msgq_num_used_get(&udp_adapter_ipv6.receive_queue));
  return 1;
}

static int exercise_ipv6_core_e2e(uim_zephyr_runtime_config_t *config,
                                  uint64_t *generation) {
  const uim_zephyr_udp_ipv6_config_t ipv6_config = {
      .local_locator = UIM_IPV6_LOCAL_LOCATOR,
      .local_address = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
                        0U, 0U, 0U, 1U},
      .local_port_host_order = UIM_IPV6_LOCAL_PORT,
      .local_scope_id = 0U,
      .peers = udp_ipv6_peers,
      .peer_count = ARRAY_SIZE(udp_ipv6_peers)};
  uim_zephyr_udp_stats_t stats;
  uim_zephyr_pool_stats_t peer_pool_stats;
  uim_status_t status;
  unsigned int peer0_frames;
  unsigned int peer1_frames = 0U;
  int rc;
  if (uim_zephyr_udp_open_ipv6(&udp_adapter_ipv6, &ipv6_config) != 0 ||
      uim_zephyr_udp_set_time_domain(&udp_adapter_ipv6,
                                     config->runtime.time_domain_id) != 0)
    return 0;
  if (!exercise_ipv6_endpoint_rejection()) {
    (void)uim_zephyr_udp_close(&udp_adapter_ipv6);
    return 0;
  }
  rc = udp_ipv6_peer_start();
  if (rc != 0) {
    (void)uim_zephyr_udp_close(&udp_adapter_ipv6);
    return 0;
  }
  atomic_clear(&udp_ipv6_e2e_done);
  atomic_clear(&udp_ipv6_e2e_failed);
  config->prepare = uim_zephyr_udp_prepare;
  config->started = udp_ipv6_started;
  config->provider_request = NULL;
  config->provider_cancel = NULL;
  config->provider_timeout = NULL;
  config->completion = NULL;
  config->stopped = owner_stopped;
  config->transport_service = udp_ipv6_service;
  config->context = &udp_adapter_ipv6;
  if (uim_zephyr_runtime_start(config, generation) != 0) {
    (void)udp_ipv6_peer_stop();
    (void)uim_zephyr_udp_close(&udp_adapter_ipv6);
    return 0;
  }
  for (uint32_t wait_ms = 0U; wait_ms < 10000U &&
                               atomic_get(&udp_ipv6_e2e_done) == 0 &&
                               atomic_get(&udp_ipv6_e2e_failed) == 0;
       ++wait_ms)
    k_sleep(K_MSEC(1));
  if (atomic_get(&udp_ipv6_e2e_done) == 0)
    (void)uim_zephyr_runtime_request_stop();
  rc = uim_zephyr_runtime_join(K_SECONDS(5), &status);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  thread_analyzer_run(resource_stack_callback);
  printk("UIM_RESOURCE_THREAD_SUMMARY owner=%zu/%zu udp_rx=%zu/%zu net_rx=%zu/%zu peer0=%zu/%zu peer1=%zu/%zu net_matches=%u peer0_matches=%u peer1_matches=%u\n",
         resource_owner_stack_size, resource_owner_stack_used,
         resource_udp_rx_stack_size, resource_udp_rx_stack_used,
         resource_net_rx_stack_size, resource_net_rx_stack_used,
         resource_peer0_stack_size, resource_peer0_stack_used,
         resource_peer1_stack_size, resource_peer1_stack_used,
         resource_net_rx_matches, resource_peer0_matches,
         resource_peer1_matches);
  printk("UIM_RESOURCE_THREAD_MATCH_STATUS %s\n",
         resource_net_rx_matches == 2U && resource_peer0_matches == 1U &&
                 resource_peer1_matches == 1U
             ? "PASS"
             : "FAIL");
#endif
  const int peer_rc = udp_ipv6_peer_stop();
  const int close_rc = uim_zephyr_udp_close(&udp_adapter_ipv6);
  uim_zephyr_udp_get_stats(&udp_adapter_ipv6, &stats);
  uim_zephyr_pool_get_stats(&udp_peer_core_pool, &peer_pool_stats);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  peer0_frames = (unsigned int)atomic_get(&udp_peer_ipv6_frames[0]);
  peer1_frames = (unsigned int)atomic_get(&udp_peer_ipv6_frames[1]);
#else
  peer0_frames = (unsigned int)atomic_get(&udp_peer_ipv6_frames[0]);
#endif
  if (rc != 0 || status != UIM_OK || peer_rc != 0 || close_rc != 0 ||
      atomic_get(&udp_ipv6_e2e_done) == 0 ||
      atomic_get(&udp_ipv6_e2e_failed) != 0 ||
      stats.sent_to_socket != ARRAY_SIZE(udp_ipv6_payload_sizes) ||
      stats.received_datagrams != ARRAY_SIZE(udp_ipv6_payload_sizes) + 1U ||
      stats.delivered_frames != ARRAY_SIZE(udp_ipv6_payload_sizes) ||
      stats.source_endpoint_mismatch != 1U || stats.send_errors != 0U ||
      peer0_frames != (UIM_IPV6_PEER_COUNT > 1U ? 3U : 5U) ||
      peer1_frames != (UIM_IPV6_PEER_COUNT > 1U ? 2U : 0U)) {
    printk("UIM_IPV6_E2E_FAIL join=%d status=%d peer_close=%d adapter_close=%d done=%d failed=%d tx=%u rx=%u delivered=%u mismatch=%u peer_rx=%d errors=%u\n",
           rc, (int)status, peer_rc, close_rc,
           (int)atomic_get(&udp_ipv6_e2e_done),
           (int)atomic_get(&udp_ipv6_e2e_failed), stats.sent_to_socket,
           stats.received_datagrams, stats.delivered_frames,
           stats.source_endpoint_mismatch,
           (int)(peer0_frames + peer1_frames),
           stats.send_errors);
    return 0;
  }
  printk("UIM_IPV6_CORE_UDP_E2E_OK frames=%u max_frame=%u local_socket_accepts=%u peer_core_rx_tx=%u local_core_deliver=%u endpoint_mismatch_rejected=%u peer_pool_capacity=%u peer_pool_peak=%u peer_pool_live=%u\n",
         (unsigned int)ARRAY_SIZE(udp_ipv6_payload_sizes),
         (unsigned int)UIM_CORE_MESSAGE_MAX_FRAME_V1,
         stats.sent_to_socket,
         peer0_frames + peer1_frames,
         stats.delivered_frames, stats.source_endpoint_mismatch,
         (unsigned int)sizeof(udp_peer_core_region),
         (unsigned int)peer_pool_stats.peak_bytes,
         (unsigned int)peer_pool_stats.committed_bytes);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  printk("UIM_IPV6_PEER_RESOURCE logical_peers=%u peer0_frames=%u peer1_frames=%u peer_responder_threads=%u\n",
         (unsigned int)UIM_IPV6_PEER_COUNT, peer0_frames, peer1_frames,
         (unsigned int)UIM_IPV6_PEER_COUNT);
#endif
  return 1;
}
#endif

static uim_status_t udp_peer_core_reply(const uint8_t *frame,
                                        size_t frame_size,
                                        int socket_fd,
                                        const struct sockaddr_storage *remote,
                                        socklen_t remote_size,
                                        uint64_t local_locator,
                                        uint16_t reply_type,
                                        int echo_payload) {
  uim_allocator_v1_t allocator;
  uim_core_config_v1_t core_config;
  uim_core_runtime_config_v1_t runtime_config;
  uim_core_messaging_config_v1_t messaging;
  uim_core_t *core = NULL;
  uim_core_runtime_t *runtime = NULL;
  uim_core_poll_result_v1_t poll;
  uim_time_point_v1_t now;
  uim_core_message_view_v1_t received;
  uim_core_message_view_v1_t outgoing;
  uim_core_message_id_v1_t outgoing_id;
  uint8_t payload[UIM_CORE_MESSAGE_MAX_PAYLOAD_V1];
  uint8_t reply_frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  uint64_t required = 0U;
  const uint32_t max_payload =
      echo_payload ? UIM_CORE_MESSAGE_MAX_PAYLOAD_V1 : 64U;
  uim_status_t status;
  ssize_t sent;

  uim_zephyr_pool_init(&udp_peer_core_pool, udp_peer_core_region,
                       sizeof(udp_peer_core_region), udp_peer_core_records,
                       ARRAY_SIZE(udp_peer_core_records));
  memset(&allocator, 0, sizeof(allocator));
  memset(&core_config, 0, sizeof(core_config));
  memset(&runtime_config, 0, sizeof(runtime_config));
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &udp_peer_core_pool;
  allocator.allocate = core_allocate;
  allocator.deallocate = core_deallocate;
  allocator.instance_budget_bytes = sizeof(udp_peer_core_region);
  core_config.struct_size = (uint32_t)sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  runtime_config.struct_size = (uint32_t)sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = 4U;
  runtime_config.max_event_payload_bytes = max_payload;
  runtime_config.timer_capacity = 2U;
  runtime_config.operation_capacity = 2U;
  runtime_config.completion_capacity = 2U;
  runtime_config.max_request_bytes = max_payload;
  runtime_config.max_result_bytes = max_payload;
  runtime_config.time_domain_id = 1U;
  runtime_config.epoch_id = 1U;

  status = uim_core_create(&core_config, &allocator, &core);
  if (status == UIM_OK) status = uim_core_init(core);
  if (status == UIM_OK)
    status = uim_core_runtime_open(core, &runtime_config, &runtime);
  memset(&messaging, 0, sizeof(messaging));
  messaging.struct_size = (uint32_t)sizeof(messaging);
  messaging.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  messaging.local_address = local_locator;
  messaging.session_generation = 1U;
  messaging.outbound_capacity = 4U;
  messaging.inbound_capacity = 4U;
  messaging.max_payload_bytes = max_payload;
  if (status == UIM_OK)
    status = uim_core_runtime_messaging_configure(runtime, &messaging);
  if (status == UIM_OK) status = uim_core_start(core);

  memset(&now, 0, sizeof(now));
  now.struct_size = (uint32_t)sizeof(now);
  now.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  now.time_domain_id = 1U;
  now.epoch_id = 1U;
  now.nanoseconds = (uint64_t)k_uptime_get_32() * UINT64_C(1000000);
  memset(&poll, 0, sizeof(poll));
  poll.struct_size = (uint32_t)sizeof(poll);
  poll.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  poll.next_wake.struct_size = (uint32_t)sizeof(poll.next_wake);
  poll.next_wake.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (status == UIM_OK)
    status = uim_core_runtime_poll(runtime, &now, 4U, &poll);
  if (status == UIM_OK)
    status = uim_core_runtime_message_deliver_at(runtime, frame, frame_size,
                                                 &now);
  memset(&received, 0, sizeof(received));
  received.struct_size = (uint32_t)sizeof(received);
  received.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  if (status == UIM_OK)
    status = uim_core_runtime_message_receive(runtime, &received, payload,
                                              sizeof(payload), &required);
  if (status == UIM_OK && !echo_payload &&
      (received.message_type != 77U || required != 8U ||
       memcmp(payload, "loopback", 8U) != 0))
    status = UIM_ERR_INVALID_ARGUMENT;
  if (status == UIM_OK)
    status = uim_core_runtime_message_send(
        runtime, received.source_address, reply_type,
        echo_payload ? payload : (const uint8_t *)"udp-reply",
        echo_payload ? (size_t)required : 9U, &outgoing_id);
  memset(&outgoing, 0, sizeof(outgoing));
  outgoing.struct_size = (uint32_t)sizeof(outgoing);
  outgoing.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  if (status == UIM_OK)
    status = uim_core_runtime_message_outbound_peek(
        runtime, &outgoing, reply_frame, sizeof(reply_frame), &required);
  if (status == UIM_OK &&
      (required > sizeof(reply_frame) || remote == NULL || remote_size == 0U))
    status = UIM_ERR_INVALID_ARGUMENT;
  if (status == UIM_OK) {
    sent = zsock_sendto(socket_fd, reply_frame, (size_t)required,
                        ZSOCK_MSG_DONTWAIT,
                        (const struct sockaddr *)remote, remote_size);
    if (sent != (ssize_t)required)
      status = UIM_ERR_INTERNAL;
    else
      status = uim_core_runtime_message_outbound_consume(runtime, &outgoing_id);
  }
  if (status == UIM_OK)
    printk("UIM_ZEPHYR_UDP_PEER_CORE_REPLY type=%u frame_bytes=%llu payload_bytes=%llu\n",
           (unsigned int)reply_type, (unsigned long long)required,
           (unsigned long long)(echo_payload ? required -
                                                   UIM_CORE_MESSAGE_WIRE_HEADER_SIZE_V1
                                             : 8U));

  if (runtime != NULL) (void)uim_core_runtime_quiesce(runtime);
  if (core != NULL) {
    uim_core_state_t state;
    if (uim_core_get_state(core, &state) == UIM_OK &&
        state == UIM_STATE_RUNNING)
      (void)uim_core_request_stop(core);
  }
  if (runtime != NULL && uim_core_runtime_close(&runtime) != UIM_OK &&
      status == UIM_OK)
    status = UIM_ERR_INTERNAL;
  if (core != NULL && uim_core_destroy(&core) != UIM_OK && status == UIM_OK)
    status = UIM_ERR_INTERNAL;
  return status;
}

static void udp_peer_entry(void *arg, void *unused_b, void *unused_c) {
  struct zsock_pollfd poll_fd;
  uint8_t frame[UIM_CORE_MESSAGE_MAX_FRAME_V1 + 1U];
  (void)arg;
  (void)unused_b;
  (void)unused_c;
  memset(&poll_fd, 0, sizeof(poll_fd));
  poll_fd.fd = udp_peer_socket;
  poll_fd.events = ZSOCK_POLLIN;
  while (atomic_get(&udp_peer_stopping) == 0) {
    const int ready = zsock_poll(&poll_fd, 1, 100);
    if (atomic_get(&udp_peer_stopping) != 0) break;
    if (ready <= 0 || (poll_fd.revents & ZSOCK_POLLIN) == 0) continue;
    struct sockaddr_storage source;
    socklen_t source_size = sizeof(source);
    const ssize_t received = zsock_recvfrom(
        udp_peer_socket, frame, sizeof(frame), ZSOCK_MSG_DONTWAIT,
        (struct sockaddr *)&source, &source_size);
    if (received <= 0) continue;
    if ((size_t)received > UIM_CORE_MESSAGE_MAX_FRAME_V1) continue;
    atomic_set(&udp_peer_received, 1);
    const uim_status_t reply_status = udp_peer_core_reply(
        frame, (size_t)received, udp_peer_socket, &source, source_size,
        uim_zephyr_udp_locator_ipv4(UINT32_C(0x7f000001), 42423U), 78U, 0);
    if (reply_status != UIM_OK) {
      printk("UIM_ZEPHYR_UDP_PEER_CORE_FAIL status=%d\n",
             (int)reply_status);
      atomic_set(&udp_loopback_failed, 1);
      (void)uim_zephyr_runtime_request_stop();
      continue;
    }
    atomic_set(&udp_peer_reply_sent, 1);
  }
}

static int udp_peer_start(void) {
  struct sockaddr_in local;
  udp_peer_socket = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (udp_peer_socket < 0) return -errno;
  memset(&local, 0, sizeof(local));
  local.sin_family = AF_INET;
  local.sin_port = sys_cpu_to_be16(42423U);
  local.sin_addr.s_addr = sys_cpu_to_be32(UINT32_C(0x7f000001));
  if (zsock_bind(udp_peer_socket, (const struct sockaddr *)&local,
                 sizeof(local)) < 0) {
    const int rc = -errno;
    (void)zsock_close(udp_peer_socket);
    udp_peer_socket = -1;
    return rc;
  }
  atomic_clear(&udp_peer_stopping);
  atomic_clear(&udp_peer_received);
  atomic_clear(&udp_peer_reply_sent);
  if (k_thread_create(&udp_peer_thread, udp_peer_stack,
                      K_THREAD_STACK_SIZEOF(udp_peer_stack), udp_peer_entry,
                      NULL, NULL, NULL, K_PRIO_PREEMPT(9), 0, K_NO_WAIT) ==
      NULL) {
    (void)zsock_close(udp_peer_socket);
    udp_peer_socket = -1;
    return -EAGAIN;
  }
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  (void)k_thread_name_set(&udp_peer_thread, "uim_peer");
#endif
  return 0;
}

static int udp_peer_stop(void) {
  int rc;
  if (udp_peer_socket < 0) return -EINVAL;
  atomic_set(&udp_peer_stopping, 1);
  rc = k_thread_join(&udp_peer_thread, K_SECONDS(2));
  if (rc != 0) return rc;
  rc = zsock_close(udp_peer_socket);
  if (rc < 0) return -errno;
  udp_peer_socket = -1;
  return 0;
}

static void transport_producer_entry(void *arg, void *unused_b, void *unused_c) {
  const transport_producer_context_t *producer = arg;
  (void)unused_b;
  (void)unused_c;
  for (uint32_t i = 0U; i < 4U; ++i) {
    const uint32_t item = producer->first_value + i;
    atomic_inc(&transport_expected);
    if (k_msgq_put(&transport_test_queue, &item, K_NO_WAIT) != 0) {
      atomic_dec(&transport_expected);
      atomic_inc(&transport_rejected);
      continue;
    }
    if (uim_zephyr_runtime_wake(producer->generation) == 0)
      atomic_inc(&transport_producer_wakes);
    else
      atomic_inc(&transport_producer_wake_errors);
  }
  atomic_inc(&transport_producers_done);
}

static void provider_request(uim_core_runtime_t *runtime,
                             const uim_provider_request_v1_t *request,
                             const void *payload, uint64_t generation,
                             void *context) {
  (void)context;
  if (!uim_zephyr_clock_observe(&sample_clock, k_uptime_get_32(), generation,
                                &owner_now_ns)) return;
  printk("UIM_PROVIDER_REQUEST generation=%llu provider=%llu sequence=%llu size=%llu\n",
         (unsigned long long)generation,
         (unsigned long long)request->provider_id,
         (unsigned long long)request->sequence,
         (unsigned long long)request->request_size);
  if (request->request_size == 4U && memcmp(payload, "ping", 4U) == 0) {
    uim_periodic_source_config_v1_t source_config;
    memset(&source_config, 0, sizeof(source_config));
    source_config.struct_size = (uint32_t)sizeof(source_config);
    source_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.provider_id = 99U;
    source_config.operation_kind = 1U;
    source_config.period_ns = UINT64_C(1000000000);
    source_config.first_deadline.struct_size =
        (uint32_t)sizeof(source_config.first_deadline);
    source_config.first_deadline.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_config.first_deadline.time_domain_id = 1U;
    source_config.first_deadline.epoch_id = generation;
    source_config.first_deadline.nanoseconds = owner_now_ns;
    source_config.template_bytes = "a";
    source_config.template_size = 1U;
    uim_status_t source_status = uim_core_runtime_periodic_source_start(
        runtime, &source_config, &wake_sources[0]);
    if (source_status != UIM_OK) {
      printk("UIM_ZEPHYR_FAIL source_a=%d now=%llu\n", (int)source_status,
             (unsigned long long)owner_now_ns);
      return;
    }
    source_config.template_bytes = "b";
    source_status = uim_core_runtime_periodic_source_start(
        runtime, &source_config, &wake_sources[1]);
    if (source_status != UIM_OK) {
      printk("UIM_ZEPHYR_FAIL source_b=%d now=%llu\n", (int)source_status,
             (unsigned long long)owner_now_ns);
      return;
    }
    if (uim_zephyr_runtime_provider_complete(
            generation, &request->operation_id, UIM_PROVIDER_OUTCOME_SUCCESS,
            0U, "pong", 4U) == 0) return;
  } else if (request->request_size == 6U &&
             memcmp(payload, "cancel", 6U) == 0) {
    if (uim_core_runtime_operation_cancel(runtime, &request->operation_id) ==
        UIM_OK) return;
  } else if (request->request_size == 7U &&
             memcmp(payload, "timeout", 7U) == 0) {
    printk("UIM_PROVIDER_TIMEOUT_ARMED generation=%llu\n",
           (unsigned long long)generation);
    return;
  } else if (request->request_size == 5U &&
             memcmp(payload, "delay", 5U) == 0) {
    /* Queue the reply after its deadline while the owner callback is still
     * running; it must be marked UNKNOWN before the reply is applied. */
    k_busy_wait(2000U);
    (void)uim_zephyr_runtime_provider_complete(
        generation, &request->operation_id, UIM_PROVIDER_OUTCOME_SUCCESS,
        0U, "late", 4U);
    printk("UIM_PROVIDER_LATE_QUEUED generation=%llu\n",
           (unsigned long long)generation);
    return;
  } else if (request->provider_id == 99U && request->request_size == 1U &&
             (*(const char *)payload == 'a' || *(const char *)payload == 'b')) {
    const size_t source_index = *(const char *)payload == 'a' ? 0U : 1U;
    if (uim_core_runtime_periodic_source_stop(
            runtime, &wake_sources[source_index]) == UIM_OK) return;
  }
  {
    printk("UIM_ZEPHYR_FAIL provider request handling\n");
    (void)uim_zephyr_runtime_request_stop();
  }
}

static void provider_cancel(const uim_provider_cancel_v1_t *cancel,
                            uint64_t generation, void *context) {
  (void)context;
  printk("UIM_PROVIDER_CANCEL generation=%llu sequence=%llu\n",
         (unsigned long long)generation,
         (unsigned long long)cancel->sequence);
  (void)uim_zephyr_runtime_provider_complete(
      generation, &cancel->operation_id, UIM_PROVIDER_OUTCOME_CANCELLED,
      0U, NULL, 0U);
  (void)uim_zephyr_runtime_provider_complete(
      generation, &cancel->operation_id, UIM_PROVIDER_OUTCOME_SUCCESS,
      0U, "late", 4U);
}

static void completion(const uim_completion_view_v1_t *view,
                       const void *result, void *context) {
  uim_periodic_source_view_v1_t source_view;
  (void)context;
  printk("UIM_PROVIDER_DONE generation=%llu state=%u size=%llu payload=%.*s\n",
         (unsigned long long)owner_generation, view->terminal_state,
         (unsigned long long)view->result_size, (int)view->result_size,
         (const char *)result);
  completed_count++;
  for (size_t i = 0U; i < ARRAY_SIZE(wake_sources); ++i) {
    uim_status_t source_status;
    if (wake_sources[i].opaque[0] == 0U && wake_sources[i].opaque[1] == 0U)
      continue;
    memset(&source_view, 0, sizeof(source_view));
    source_view.struct_size = (uint32_t)sizeof(source_view);
    source_view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
    source_status = uim_core_runtime_periodic_source_status(
        owner_runtime, &wake_sources[i], &source_view);
    printk("UIM_SOURCE_STATUS index=%u status=%d state=%u\n", (unsigned int)i,
           (int)source_status,
           source_view.state);
    if (source_status == UIM_OK &&
        source_view.state == UIM_PERIODIC_SOURCE_STATE_STOPPED) {
      const uim_status_t release_status =
          uim_core_runtime_periodic_source_release(owner_runtime,
                                                   &wake_sources[i]);
      printk("UIM_SOURCE_RELEASE index=%u status=%d\n", (unsigned int)i,
             (int)release_status);
      if (release_status == UIM_OK) memset(&wake_sources[i], 0,
                                           sizeof(wake_sources[i]));
    }
  }
  if (completed_count == 6U) atomic_set(&provider_completions_done, 1);
}

static void provider_timeout(uim_core_runtime_t *runtime,
                             const uim_operation_id_v1_t *operation,
                             void *context) {
  uim_operation_view_v1_t view;
  (void)context;
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_operation_status(runtime, operation, &view) != UIM_OK ||
      view.state != UIM_OPERATION_STATE_OUTCOME_UNKNOWN) {
    printk("UIM_ZEPHYR_FAIL timeout state=%u completions=%u\n", view.state,
           completed_count);
    (void)uim_zephyr_runtime_request_stop();
    return;
  }
  printk("UIM_PROVIDER_TIMEOUT state=%u\n", view.state);
  /* A late provider reply resolves UNKNOWN; it must not be mistaken for a
   * reply that arrived before the deadline. */
  (void)uim_zephyr_runtime_provider_complete(
      owner_generation, operation, UIM_PROVIDER_OUTCOME_SUCCESS, 0U,
      "late", 4U);
}

static void owner_stopped(uim_status_t status, void *context) {
  uim_zephyr_pool_stats_t stats;
  (void)context;
  uim_zephyr_pool_get_stats(&uim_core_pool, &stats);
  uim_zephyr_runtime_get_stats(&last_runtime_stats);
  total_runtime_stats.provider_timeouts += last_runtime_stats.provider_timeouts;
  total_runtime_stats.stale_generation_callbacks +=
      last_runtime_stats.stale_generation_callbacks;
  total_runtime_stats.rejected_completions +=
      last_runtime_stats.rejected_completions;
  total_runtime_stats.queue_full += last_runtime_stats.queue_full;
  total_runtime_stats.poll_count += last_runtime_stats.poll_count;
  total_runtime_stats.immediate_work_polls +=
      last_runtime_stats.immediate_work_polls;
  printk("UIM_ZEPHYR_STOP status=%d pool_live=%u pool_peak=%u\n", (int)status,
         (unsigned int)stats.allocation_count, (unsigned int)stats.peak_bytes);
  printk("UIM_ZEPHYR_EVENTS timeout=%u stale_generation=%u rejected=%u full=%u polls=%u immediate=%u\n",
         total_runtime_stats.provider_timeouts,
         total_runtime_stats.stale_generation_callbacks,
         total_runtime_stats.rejected_completions, total_runtime_stats.queue_full,
         total_runtime_stats.poll_count,
         total_runtime_stats.immediate_work_polls);
  printk("UIM_ZEPHYR_POLL immediate=%u polls=%u\n",
         total_runtime_stats.immediate_work_polls,
         total_runtime_stats.poll_count);
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  if (atomic_get(&udp_resource_capture) != 0) {
    size_t unused = 0U;
    resource_owner_stack_status =
        k_thread_stack_space_get(k_current_get(), &unused);
    resource_owner_stack_size = CONFIG_UIM_ZEPHYR_OWNER_STACK_SIZE;
    if (resource_owner_stack_status == 0)
      resource_owner_stack_used = resource_owner_stack_size - unused;
  }
#endif
}

#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
static uint32_t udp_send_failure_service(uim_core_runtime_t *runtime,
                                         uint64_t generation,
                                         uint32_t work_budget,
                                         void *context) {
  uim_core_message_view_v1_t view;
  uint8_t frame[UIM_CORE_MESSAGE_MAX_FRAME_V1];
  uint64_t required = 0U;
  const uint32_t handled = uim_zephyr_udp_service(
      runtime, generation, work_budget, context);
  if (handled == 0U) return 0U;
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  if (uim_core_runtime_message_outbound_peek(runtime, &view, frame,
                                             sizeof(frame), &required) !=
      UIM_CORE_RUNTIME_ERR_EMPTY) {
    atomic_set(&udp_loopback_failed, 1);
    return handled;
  }
  atomic_set(&udp_failure_outbox_empty, 1);
  k_sem_give(&udp_failure_outbox_seen);
  return handled;
}

static void udp_generation_started_cb(uim_core_t *core,
                                      uim_core_runtime_t *runtime,
                                      uint64_t generation, void *context) {
  (void)core;
  (void)runtime;
  (void)generation;
  (void)context;
  k_sem_give(&udp_generation_started);
}

static uint32_t udp_generation_service_cb(uim_core_runtime_t *runtime,
                                          uint64_t generation,
                                          uint32_t work_budget,
                                          void *context) {
  uim_core_message_view_v1_t view;
  uint8_t payload[64];
  uint64_t required = 0U;
  const uint32_t handled = uim_zephyr_udp_service(
      runtime, generation, work_budget, context);
  memset(&view, 0, sizeof(view));
  view.struct_size = (uint32_t)sizeof(view);
  view.abi_version = UIM_CORE_MESSAGING_ABI_VERSION_1;
  if (uim_core_runtime_message_receive(runtime, &view, payload, sizeof(payload),
                                       &required) !=
      UIM_CORE_RUNTIME_ERR_EMPTY)
    atomic_set(&udp_generation_check_failed, 1);
  k_sem_give(&udp_generation_checked);
  return handled;
}

static void resource_stack_callback(struct thread_analyzer_info *info) {
  const char *role = "other";
  if (strcmp(info->name, resource_owner_name) == 0)
    role = "owner";
  else if (strcmp(info->name, resource_udp_rx_name) == 0) {
    role = "udp_rx";
    resource_udp_rx_stack_size = info->stack_size;
    resource_udp_rx_stack_used = info->stack_used;
    if (resource_stack_match_active) resource_udp_rx_matches++;
  } else if (strcmp(info->name, "rx_q[0]") == 0) {
    resource_net_rx_stack_size = info->stack_size;
    resource_net_rx_stack_used = info->stack_used;
    resource_net_rx_matches++;
  } else if (strcmp(info->name, "uim_ipv6_peer0") == 0) {
    resource_peer0_stack_size = info->stack_size;
    resource_peer0_stack_used = info->stack_used;
    resource_peer0_matches++;
  } else if (strcmp(info->name, "uim_ipv6_peer1") == 0) {
    resource_peer1_stack_size = info->stack_size;
    resource_peer1_stack_used = info->stack_used;
    resource_peer1_matches++;
  }
  printk("UIM_RESOURCE_THREAD role=%s name=%s stack_bytes=%zu used_bytes=%zu unused_bytes=%zu\n",
         role, info->name, info->stack_size, info->stack_used,
         info->stack_size - info->stack_used);
}

static void udp_test_close_entry(void *arg, void *unused_b, void *unused_c) {
  (void)unused_b;
  (void)unused_c;
  udp_test_close_result = uim_zephyr_udp_close((uim_zephyr_udp_t *)arg);
  k_sem_give(&udp_test_close_done);
}

static int send_udp_probe(uint16_t port) {
  struct sockaddr_in remote;
  const uint8_t byte = 0xA5U;
  const int sender = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  int rc;
  if (sender < 0) return -errno;
  memset(&remote, 0, sizeof(remote));
  remote.sin_family = AF_INET;
  remote.sin_port = sys_cpu_to_be16(port);
  remote.sin_addr.s_addr = sys_cpu_to_be32(UINT32_C(0x7f000001));
  rc = zsock_sendto(sender, &byte, sizeof(byte), 0,
                    (const struct sockaddr *)&remote, sizeof(remote));
  if (rc != (int)sizeof(byte)) rc = -EIO;
  else rc = 0;
  (void)zsock_close(sender);
  return rc;
}

static int run_rx_close_probe(uim_zephyr_udp_t *adapter, uint16_t port,
                              uint64_t generation, int expect_timeout,
                              uint32_t *max_close_ms) {
  uim_zephyr_udp_stats_t stats;
  uint32_t close_elapsed = 0U;
  uint32_t close_start;
  int socket_fd;
  int rc = 0;
  int stage = 0;
  int close_thread_started = 0;
  wp3_c1_a1_test_watch_adapter(adapter);
  if (uim_zephyr_udp_open(adapter, UINT32_C(0x7f000001), port) != 0 ||
      uim_zephyr_udp_set_time_domain(adapter, 1U) != 0 ||
      uim_zephyr_udp_bind_generation(adapter, generation) != 0) {
    printk("UIM_ZEPHYR_DIAG rx_close stage=0 active=%d fd=%d\n",
           (int)atomic_get(&adapter->active), adapter->socket_fd);
    return 0;
  }
  stage = 1;
  socket_fd = adapter->socket_fd;
  wp3_c1_a1_test_pause_next_receive();
  if (send_udp_probe(port) != 0 ||
      wp3_c1_a1_test_wait_receive_paused(K_SECONDS(2)) != 0)
    goto fail;

  stage = 2;
  udp_test_close_result = -9999;
  k_sem_reset(&udp_test_close_done);
  if (k_thread_create(&udp_test_close_thread, udp_test_close_stack,
                      K_THREAD_STACK_SIZEOF(udp_test_close_stack),
                      udp_test_close_entry, adapter, NULL, NULL,
                      K_PRIO_PREEMPT(8), 0, K_NO_WAIT) == NULL)
    goto fail_release;
  close_thread_started = 1;
  stage = 3;
  if (wp3_c1_a1_test_wait_rx_join(K_SECONDS(1)) != 0 ||
      adapter->socket_fd != socket_fd || atomic_get(&adapter->active) == 0 ||
      adapter->generation != 0U)
    goto fail_release;

  stage = 4;
  if (expect_timeout) {
    close_start = k_uptime_get_32();
    const int done_wait = k_sem_take(&udp_test_close_done, K_SECONDS(3));
    printk("UIM_ZEPHYR_DIAG close_timeout wait=%d result=%d fd=%d active=%d gen=%llu\n",
           done_wait, udp_test_close_result, adapter->socket_fd,
           (int)atomic_get(&adapter->active),
           (unsigned long long)adapter->generation);
    if (done_wait != 0 ||
        udp_test_close_result != -EAGAIN || adapter->socket_fd != socket_fd ||
        atomic_get(&adapter->active) == 0 ||
        uim_zephyr_udp_open(&udp_adapter, UINT32_C(0x7f000001), 42431U) !=
            -EBUSY)
      goto fail_release;
    close_elapsed = k_uptime_get_32() - close_start;
    stage = 5;
    wp3_c1_a1_test_release_receive();
    if (k_thread_join(&udp_test_close_thread, K_SECONDS(1)) != 0)
      goto fail;
    close_thread_started = 0;
    close_start = k_uptime_get_32();
    rc = uim_zephyr_udp_close(adapter);
    close_elapsed = k_uptime_get_32() - close_start;
  } else {
    close_start = k_uptime_get_32();
    wp3_c1_a1_test_release_receive();
    if (k_sem_take(&udp_test_close_done, K_SECONDS(3)) != 0 ||
        udp_test_close_result != 0)
      goto fail_release;
    close_elapsed = k_uptime_get_32() - close_start;
    if (k_thread_join(&udp_test_close_thread, K_SECONDS(1)) != 0)
      goto fail;
    close_thread_started = 0;
  }
  stage = 6;
  if (rc != 0 || adapter->socket_fd != -1 ||
      atomic_get(&adapter->active) != 0 || adapter->generation != 0U) {
    printk("UIM_ZEPHYR_DIAG rx_close stage=%d rc=%d active=%d fd=%d gen=%llu\n",
           stage, rc, (int)atomic_get(&adapter->active), adapter->socket_fd,
           (unsigned long long)adapter->generation);
    return 0;
  }
  uim_zephyr_udp_get_stats(adapter, &stats);
  if (stats.received_datagrams != 1U || stats.queued_frames != 1U ||
      stats.wake_errors != 0U ||
      k_msgq_num_used_get(&adapter->receive_queue) != 0U)
    return 0;
  if (close_elapsed > *max_close_ms) *max_close_ms = close_elapsed;
  if (uim_zephyr_udp_open(adapter, UINT32_C(0x7f000001), port) != 0 ||
      uim_zephyr_udp_close(adapter) != 0)
    return 0;
  return 1;

fail_release:
  printk("UIM_ZEPHYR_DIAG rx_close stage=%d rc=%d result=%d active=%d fd=%d\n",
         stage, rc, udp_test_close_result, (int)atomic_get(&adapter->active),
         adapter->socket_fd);
  wp3_c1_a1_test_release_receive();
  if (close_thread_started)
    (void)k_thread_join(&udp_test_close_thread, K_SECONDS(4));
fail:
  wp3_c1_a1_test_release_receive();
  if (atomic_get(&adapter->active) != 0)
    (void)uim_zephyr_udp_close(adapter);
  return 0;
}

static int exercise_udp_send_failure_repeat(
    uim_zephyr_runtime_config_t *config, uint32_t repeat) {
  uint32_t max_stop_join_ms = 0U;
  for (uint32_t i = 0U; i < repeat; ++i) {
    uim_zephyr_udp_stats_t stats;
    uim_status_t status = UIM_ERR_INVALID_STATE;
    uint64_t generation = 0U;
    uint32_t started_at;
    uint32_t elapsed;
    wp3_c1_a1_test_watch_adapter(&udp_adapter);
    if (uim_zephyr_udp_open(&udp_adapter, UINT32_C(0x7f000001), 42424U) != 0 ||
        uim_zephyr_udp_set_time_domain(&udp_adapter,
                                       config->runtime.time_domain_id) != 0)
      return 0;
    atomic_clear(&udp_failure_outbox_empty);
    atomic_clear(&udp_loopback_failed);
    k_sem_reset(&udp_failure_outbox_seen);
    wp3_c1_a1_test_fail_sends(1, EIO);
    config->prepare = uim_zephyr_udp_prepare;
    config->started = udp_loopback_started;
    config->provider_request = NULL;
    config->provider_cancel = NULL;
    config->provider_timeout = NULL;
    config->completion = NULL;
    config->stopped = owner_stopped;
    config->transport_service = udp_send_failure_service;
    config->context = &udp_adapter;
    if (uim_zephyr_runtime_start(config, &generation) != 0 ||
        wp3_c1_a1_test_wait_send_failure(K_SECONDS(2)) != 0 ||
        k_sem_take(&udp_failure_outbox_seen, K_SECONDS(2)) != 0)
      goto fail;
    started_at = k_uptime_get_32();
    for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
      uim_zephyr_udp_get_stats(&udp_adapter, &stats);
      if (stats.send_errors == 1U) break;
      k_sleep(K_MSEC(1));
    }
    uim_zephyr_udp_get_stats(&udp_adapter, &stats);
    if (stats.send_errors != 1U || stats.sent_to_socket != 0U ||
        atomic_get(&udp_failure_outbox_empty) == 0 ||
        atomic_get(&udp_loopback_failed) != 0 ||
        k_msgq_num_used_get(&udp_adapter.transmit_queue) != 0U)
      goto fail;
    if (uim_zephyr_runtime_request_stop() != 0 ||
        uim_zephyr_runtime_join(K_SECONDS(5), &status) != 0 || status != UIM_OK)
      goto fail;
    elapsed = k_uptime_get_32() - started_at;
    if (elapsed > max_stop_join_ms) max_stop_join_ms = elapsed;
    if (uim_zephyr_udp_close(&udp_adapter) != 0) return 0;
    continue;
fail:
    (void)uim_zephyr_runtime_request_stop();
    (void)uim_zephyr_runtime_join(K_SECONDS(5), &status);
    if (atomic_get(&udp_adapter.active) != 0)
      (void)uim_zephyr_udp_close(&udp_adapter);
    return 0;
  }
  printk("UIM_ZEPHYR_UDP_SEND_FAILURE_OK runs=%u max_stop_join_ms=%u\n",
         repeat, max_stop_join_ms);
  return 1;
}

static int exercise_udp_rx_close_repeats(uint32_t repeat) {
  uint32_t max_close_ms = 0U;
  for (uint32_t i = 0U; i < repeat; ++i) {
    if (!run_rx_close_probe(&udp_queue_probe, 42430U, 100U + i, 0,
                            &max_close_ms))
      return 0;
  }
  printk("UIM_ZEPHYR_UDP_RX_CLOSE_OK runs=%u max_close_ms=%u\n", repeat,
         max_close_ms);
  return 1;
}

static int exercise_udp_rx_timeout_retries(uint32_t repeat) {
  uint32_t max_close_ms = 0U;
  for (uint32_t i = 0U; i < repeat; ++i) {
    if (!run_rx_close_probe(&udp_queue_probe, 42430U, 1000U + i, 1,
                            &max_close_ms)) {
      printk("UIM_ZEPHYR_DIAG timeout_repeat failed_run=%u\n", i + 1U);
      return 0;
    }
  }
  printk("UIM_ZEPHYR_UDP_RX_TIMEOUT_RETRY_OK runs=%u timeouts=%u max_close_ms=%u\n",
         repeat, repeat, max_close_ms);
  return 1;
}

static int exercise_udp_generation_isolation(
    uim_zephyr_runtime_config_t *config) {
  uim_zephyr_udp_stats_t stats;
  uim_status_t status = UIM_ERR_INVALID_STATE;
  uint64_t old_generation = 0U;
  uint64_t new_generation = 0U;
  wp3_c1_a1_test_watch_adapter(&udp_queue_probe);
  if (uim_zephyr_udp_open(&udp_queue_probe, UINT32_C(0x7f000001), 42430U) != 0 ||
      uim_zephyr_udp_set_time_domain(&udp_queue_probe,
                                     config->runtime.time_domain_id) != 0)
    return 0;
  k_sem_reset(&udp_generation_started);
  k_sem_reset(&udp_generation_checked);
  atomic_clear(&udp_generation_check_failed);
  config->prepare = uim_zephyr_udp_prepare;
  config->started = udp_generation_started_cb;
  config->transport_service = udp_generation_service_cb;
  config->stopped = owner_stopped;
  config->context = &udp_queue_probe;
  if (uim_zephyr_runtime_start(config, &old_generation) != 0 ||
      k_sem_take(&udp_generation_started, K_SECONDS(2)) != 0)
    goto fail;
  wp3_c1_a1_test_pause_next_receive();
  if (send_udp_probe(42430U) != 0 ||
      wp3_c1_a1_test_wait_receive_paused(K_SECONDS(2)) != 0 ||
      uim_zephyr_runtime_request_stop() != 0 ||
      uim_zephyr_runtime_join(K_SECONDS(5), &status) != 0 || status != UIM_OK)
    goto fail_release;
  udp_test_close_result = -9999;
  k_sem_reset(&udp_test_close_done);
  if (k_thread_create(&udp_test_close_thread, udp_test_close_stack,
                      K_THREAD_STACK_SIZEOF(udp_test_close_stack),
                      udp_test_close_entry, &udp_queue_probe, NULL, NULL,
                      K_PRIO_PREEMPT(8), 0, K_NO_WAIT) == NULL)
    goto fail_release;
  if (wp3_c1_a1_test_wait_rx_join(K_SECONDS(1)) != 0 ||
      udp_queue_probe.generation != 0U ||
      atomic_get(&udp_queue_probe.active) == 0)
    goto fail_release;
  wp3_c1_a1_test_release_receive();
  if (k_sem_take(&udp_test_close_done, K_SECONDS(3)) != 0 ||
      udp_test_close_result != 0 ||
      k_thread_join(&udp_test_close_thread, K_SECONDS(1)) != 0 ||
      atomic_get(&udp_queue_probe.active) != 0 ||
      udp_queue_probe.generation != 0U ||
      k_msgq_num_used_get(&udp_queue_probe.receive_queue) != 0U)
    return 0;
  uim_zephyr_udp_get_stats(&udp_queue_probe, &stats);
  if (stats.received_datagrams != 1U || stats.queued_frames != 1U ||
      stats.wake_errors != 0U || stats.delivered_frames != 0U)
    return 0;
  if (uim_zephyr_udp_open(&udp_queue_probe, UINT32_C(0x7f000001), 42430U) != 0 ||
      uim_zephyr_udp_set_time_domain(&udp_queue_probe,
                                     config->runtime.time_domain_id) != 0)
    return 0;
  k_sem_reset(&udp_generation_started);
  k_sem_reset(&udp_generation_checked);
  atomic_clear(&udp_generation_check_failed);
  if (uim_zephyr_runtime_start(config, &new_generation) != 0 ||
      k_sem_take(&udp_generation_started, K_SECONDS(2)) != 0 ||
      k_sem_take(&udp_generation_checked, K_SECONDS(2)) != 0 ||
      new_generation == old_generation ||
      atomic_get(&udp_generation_check_failed) != 0)
    goto fail;
  if (uim_zephyr_runtime_request_stop() != 0 ||
      uim_zephyr_runtime_join(K_SECONDS(5), &status) != 0 || status != UIM_OK ||
      uim_zephyr_udp_close(&udp_queue_probe) != 0)
    return 0;
  printk("UIM_ZEPHYR_UDP_GENERATION_ISOLATION_OK old=%llu new=%llu\n",
         (unsigned long long)old_generation,
         (unsigned long long)new_generation);
  return 1;
fail_release:
  wp3_c1_a1_test_release_receive();
  (void)k_thread_join(&udp_test_close_thread, K_SECONDS(4));
fail:
  (void)uim_zephyr_runtime_request_stop();
  (void)uim_zephyr_runtime_join(K_SECONDS(5), &status);
  if (atomic_get(&udp_queue_probe.active) != 0)
    (void)uim_zephyr_udp_close(&udp_queue_probe);
  return 0;
}
#endif

static int exercise_close_busy_recovery(void) {
  uim_allocator_v1_t allocator;
  uim_core_config_v1_t core_config;
  uim_core_runtime_config_v1_t runtime_config;
  uim_core_t *core = NULL;
  uim_core_runtime_t *runtime = NULL;
  uim_operation_id_v1_t operation;
  uim_provider_request_v1_t request;
  uim_provider_cancel_v1_t cancel;
  uim_completion_view_v1_t completion_view;
  uim_zephyr_pool_stats_t pool_stats;
  uint8_t request_bytes[16];
  uint64_t required = 0U;

  uim_zephyr_pool_init(&uim_core_pool, uim_core_region, sizeof(uim_core_region),
                       uim_core_records, ARRAY_SIZE(uim_core_records));
  memset(&allocator, 0, sizeof(allocator));
  memset(&core_config, 0, sizeof(core_config));
  memset(&runtime_config, 0, sizeof(runtime_config));
  allocator.struct_size = (uint32_t)sizeof(allocator);
  allocator.abi_version = UIM_ABI_VERSION_1;
  allocator.context = &uim_core_pool;
  allocator.allocate = core_allocate;
  allocator.deallocate = core_deallocate;
  allocator.instance_budget_bytes = CONFIG_UIM_CORE_HEAP_SIZE;
  core_config.struct_size = (uint32_t)sizeof(core_config);
  core_config.abi_version = UIM_ABI_VERSION_1;
  runtime_config.struct_size = (uint32_t)sizeof(runtime_config);
  runtime_config.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  runtime_config.event_capacity = 2U;
  runtime_config.max_event_payload_bytes = 64U;
  runtime_config.timer_capacity = 2U;
  runtime_config.operation_capacity = 2U;
  runtime_config.completion_capacity = 2U;
  runtime_config.max_request_bytes = sizeof(request_bytes);
  runtime_config.max_result_bytes = 16U;
  runtime_config.time_domain_id = 91U;
  runtime_config.epoch_id = 1U;
  printk("UIM_ZEPHYR_CLOSE_TEST begin\n");
  uim_status_t step_status = uim_core_create(&core_config, &allocator, &core);
  printk("UIM_ZEPHYR_CLOSE_TEST create=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_init(core);
  printk("UIM_ZEPHYR_CLOSE_TEST init=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_runtime_open(core, &runtime_config, &runtime);
  printk("UIM_ZEPHYR_CLOSE_TEST open=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_start(core);
  printk("UIM_ZEPHYR_CLOSE_TEST start=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  step_status = uim_core_runtime_operation_submit(runtime, 7U, 2U, "hold", 4U,
                                                  &operation);
  printk("UIM_ZEPHYR_CLOSE_TEST submitted=%d\n", (int)step_status);
  if (step_status != UIM_OK) return 0;
  memset(&request, 0, sizeof(request));
  request.struct_size = (uint32_t)sizeof(request);
  request.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_provider_request_next(runtime, &request, request_bytes,
                                             sizeof(request_bytes),
                                             &required) != UIM_OK ||
      uim_core_runtime_operation_cancel(runtime, &operation) != UIM_OK)
    return 0;
  printk("UIM_ZEPHYR_CLOSE_TEST cancel_queued\n");
  memset(&cancel, 0, sizeof(cancel));
  cancel.struct_size = (uint32_t)sizeof(cancel);
  cancel.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_provider_cancel_next(runtime, &cancel) != UIM_OK ||
      cancel.operation_id.opaque[0] != operation.opaque[0] ||
      cancel.operation_id.opaque[1] != operation.opaque[1] ||
      uim_core_runtime_operation_mark_unknown(
          runtime, &operation, UIM_OPERATION_UNKNOWN_REASON_HOST) != UIM_OK ||
      uim_core_runtime_quiesce(runtime) != UIM_OK ||
      uim_core_runtime_close(&runtime) != UIM_ERR_BUSY || runtime == NULL ||
      uim_core_runtime_provider_respond(
          runtime, &operation, UIM_PROVIDER_OUTCOME_CANCELLED, 0U, NULL,
          0U) != UIM_OK)
    return 0;
  printk("UIM_ZEPHYR_CLOSE_TEST busy_close_recovered\n");
  memset(&completion_view, 0, sizeof(completion_view));
  completion_view.struct_size = (uint32_t)sizeof(completion_view);
  completion_view.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  if (uim_core_runtime_completion_peek(runtime, &completion_view) != UIM_OK ||
      completion_view.terminal_state != UIM_OPERATION_STATE_CANCELLED ||
      completion_view.id.opaque[0] != operation.opaque[0] ||
      completion_view.id.opaque[1] != operation.opaque[1] ||
      uim_core_runtime_completion_consume(runtime, &operation, NULL, 0U,
                                          &required) != UIM_OK ||
      uim_core_request_stop(core) != UIM_OK ||
      uim_core_runtime_close(&runtime) != UIM_OK ||
      uim_core_destroy(&core) != UIM_OK)
    return 0;
  uim_zephyr_pool_get_stats(&uim_core_pool, &pool_stats);
  if (pool_stats.allocation_count != 0U || pool_stats.committed_bytes != 0U)
    return 0;
  printk("UIM_ZEPHYR_FAULT close_busy_recovery status=%d pool_live=%u\n",
         (int)UIM_ERR_BUSY, (unsigned int)pool_stats.allocation_count);
  return 1;
}

static int exercise_udp_queue_full(void) {
  uim_zephyr_udp_stats_t stats;
  struct sockaddr_in remote;
  const uint8_t invalid_frame = 0xA5U;
  int sender;
  if (uim_zephyr_udp_open(&udp_queue_probe, UINT32_C(0x7f000001), 42421U) != 0)
    return 0;
  sender = zsock_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (sender < 0) {
    (void)uim_zephyr_udp_close(&udp_queue_probe);
    return 0;
  }
  memset(&remote, 0, sizeof(remote));
  remote.sin_family = AF_INET;
  remote.sin_port = sys_cpu_to_be16(42421U);
  remote.sin_addr.s_addr = sys_cpu_to_be32(UINT32_C(0x7f000001));
  for (uint32_t i = 0U; i < 12U; ++i) {
    if (zsock_sendto(sender, &invalid_frame, sizeof(invalid_frame), 0,
                     (const struct sockaddr *)&remote, sizeof(remote)) != 1) {
      (void)zsock_close(sender);
      (void)uim_zephyr_udp_close(&udp_queue_probe);
      return 0;
    }
  }
  (void)zsock_close(sender);
  for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
    uim_zephyr_udp_get_stats(&udp_queue_probe, &stats);
    if (stats.receive_queue_full != 0U) break;
    k_sleep(K_MSEC(1));
  }
  uim_zephyr_udp_get_stats(&udp_queue_probe, &stats);
  const int close_status = uim_zephyr_udp_close(&udp_queue_probe);
  if (close_status != 0 || stats.queued_frames !=
                               CONFIG_UIM_ZEPHYR_UDP_RX_QUEUE_CAPACITY ||
      stats.receive_queue_full == 0U || stats.received_datagrams <
                                           CONFIG_UIM_ZEPHYR_UDP_RX_QUEUE_CAPACITY)
    return 0;
  printk("UIM_ZEPHYR_UDP_QUEUE_BOUND_OK queued=%u full=%u received=%u\n",
         stats.queued_frames, stats.receive_queue_full,
         stats.received_datagrams);
  return 1;
}

int main(void) {
  uim_zephyr_runtime_config_t config;
  uim_status_t status;
  uint64_t generation;
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  wp3_c1_a3_test_network_snapshot("boot");
#endif
  /* Exercise the real Core creation failure path with a deliberately
   * undersized bounded allocator before the normal lifecycle runs. */
  printk("UIM_ZEPHYR_FAULT_TEST_BEGIN\n");
  uint8_t exhausted_region[8] __aligned(16);
  uim_zephyr_pool_t exhausted_pool;
  uim_zephyr_pool_record_t exhausted_records[2];
  uim_allocator_v1_t exhausted_allocator;
  uim_core_config_v1_t exhausted_core_config;
  uim_core_t *failed_core = NULL;
  uim_zephyr_pool_stats_t exhausted_stats;

  memset(&exhausted_allocator, 0, sizeof(exhausted_allocator));
  memset(&exhausted_core_config, 0, sizeof(exhausted_core_config));
  uim_zephyr_pool_init(&exhausted_pool, exhausted_region,
                       sizeof(exhausted_region), exhausted_records,
                       ARRAY_SIZE(exhausted_records));
  exhausted_allocator.struct_size = (uint32_t)sizeof(exhausted_allocator);
  exhausted_allocator.abi_version = UIM_ABI_VERSION_1;
  exhausted_allocator.context = &exhausted_pool;
  exhausted_allocator.allocate = core_allocate;
  exhausted_allocator.deallocate = core_deallocate;
  exhausted_allocator.instance_budget_bytes = sizeof(exhausted_region);
  exhausted_core_config.struct_size = (uint32_t)sizeof(exhausted_core_config);
  exhausted_core_config.abi_version = UIM_ABI_VERSION_1;
  status = uim_core_create(&exhausted_core_config, &exhausted_allocator,
                           &failed_core);
  uim_zephyr_pool_get_stats(&exhausted_pool, &exhausted_stats);
  if (status == UIM_OK || failed_core != NULL ||
      exhausted_stats.allocation_count != 0U ||
      exhausted_stats.committed_bytes != 0U) {
    printk("UIM_ZEPHYR_DIAG memory_exhaustion status=%d core=%p allocations=%u committed=%u\n",
           (int)status, (void *)failed_core,
           (unsigned int)exhausted_stats.allocation_count,
           (unsigned int)exhausted_stats.committed_bytes);
    return 5;
  }
  printk("UIM_ZEPHYR_FAULT memory_exhaustion status=%d pool_live=%u\n",
         (int)status, (unsigned int)exhausted_stats.allocation_count);
  if (!exercise_close_busy_recovery()) return 6;

  uim_zephyr_pool_init(&uim_core_pool, uim_core_region, sizeof(uim_core_region),
                       uim_core_records, ARRAY_SIZE(uim_core_records));
  memset(&config, 0, sizeof(config));
  config.allocator.struct_size = (uint32_t)sizeof(config.allocator);
  config.allocator.abi_version = UIM_ABI_VERSION_1;
  config.allocator.context = &uim_core_pool;
  config.allocator.allocate = core_allocate;
  config.allocator.deallocate = core_deallocate;
  config.allocator.instance_budget_bytes = CONFIG_UIM_CORE_HEAP_SIZE;
  config.core.struct_size = (uint32_t)sizeof(config.core);
  config.core.abi_version = UIM_ABI_VERSION_1;
  config.runtime.struct_size = (uint32_t)sizeof(config.runtime);
  config.runtime.abi_version = UIM_CORE_RUNTIME_ABI_VERSION_1;
  config.runtime.event_capacity = CONFIG_UIM_ZEPHYR_EVENT_CAPACITY;
  config.runtime.max_event_payload_bytes = 64U;
  config.runtime.timer_capacity = 4U;
  config.runtime.operation_capacity = 8U;
  config.runtime.completion_capacity = 4U;
  config.runtime.max_request_bytes = CONFIG_UIM_ZEPHYR_MAX_REQUEST_BYTES;
  config.runtime.max_result_bytes = CONFIG_UIM_ZEPHYR_MAX_RESULT_BYTES;
  config.runtime.time_domain_id = 1U;
  config.started = owner_started;
  config.provider_request = provider_request;
  config.provider_cancel = provider_cancel;
  config.completion = completion;
  config.provider_timeout = provider_timeout;
  config.stopped = owner_stopped;
  config.provider_timeout_ms = 1U;
  config.transport_work_budget = 3U;
  for (unsigned int run = 0U; run < 4U; ++run) {
    uim_zephyr_pool_stats_t stats;
    uim_zephyr_runtime_stats_t runtime_stats;
    const int dispatch_run = run != 0U;
    config.transport_service = dispatch_run ? transport_service : NULL;
    k_msgq_purge(&transport_test_queue);
    atomic_clear(&transport_dispatch_count);
    atomic_clear(&transport_wrong_thread);
    atomic_clear(&transport_wrong_runtime);
    atomic_clear(&transport_wrong_budget);
    atomic_clear(&transport_expected);
    atomic_clear(&transport_processed);
    atomic_clear(&transport_rejected);
    atomic_clear(&transport_producers_done);
    atomic_clear(&transport_producer_wakes);
    atomic_clear(&transport_producer_wake_errors);
    atomic_clear(&provider_completions_done);
    if (dispatch_run) {
      for (uint32_t item = 1U; item <= 10U; ++item) {
        if (k_msgq_put(&transport_test_queue, &item, K_NO_WAIT) == 0)
          atomic_inc(&transport_expected);
        else
          atomic_inc(&transport_rejected);
      }
    }
    if (uim_zephyr_runtime_start(&config, &generation) != 0) return 1;
    if (dispatch_run) {
      if (uim_zephyr_runtime_wake(generation) != 0 ||
          uim_zephyr_runtime_wake(generation + 1U) != -EINVAL) return 1;
      transport_producer_a.generation = generation;
      transport_producer_a.first_value = 100U;
      transport_producer_b.generation = generation;
      transport_producer_b.first_value = 200U;
      if (k_thread_create(&transport_producer_thread_a,
                          transport_producer_stack_a,
                          K_THREAD_STACK_SIZEOF(transport_producer_stack_a),
                          transport_producer_entry, &transport_producer_a,
                          NULL, NULL, K_PRIO_PREEMPT(9), 0, K_NO_WAIT) == NULL ||
          k_thread_create(&transport_producer_thread_b,
                          transport_producer_stack_b,
                          K_THREAD_STACK_SIZEOF(transport_producer_stack_b),
                          transport_producer_entry, &transport_producer_b,
                          NULL, NULL, K_PRIO_PREEMPT(9), 0, K_NO_WAIT) == NULL)
        return 1;
      if (k_thread_join(&transport_producer_thread_a, K_SECONDS(1)) != 0 ||
          k_thread_join(&transport_producer_thread_b, K_SECONDS(1)) != 0)
        return 1;
    }
    for (uint32_t wait_ms = 0U;
         wait_ms < 5000U &&
         (atomic_get(&transport_processed) < atomic_get(&transport_expected) ||
          atomic_get(&provider_completions_done) == 0);
         ++wait_ms)
      k_sleep(K_MSEC(1));
    if (atomic_get(&transport_processed) != atomic_get(&transport_expected) ||
        atomic_get(&provider_completions_done) == 0) return 1;
    if (dispatch_run) {
      for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
        uim_zephyr_runtime_get_stats(&runtime_stats);
        if (runtime_stats.transport_followup_polls ==
            runtime_stats.transport_immediate_iterations) break;
        k_sleep(K_MSEC(1));
      }
      printk("UIM_ZEPHYR_TRANSPORT_POLL_CHECK immediate=%u followup=%u\n",
             runtime_stats.transport_immediate_iterations,
             runtime_stats.transport_followup_polls);
    }
    if (!dispatch_run) {
      for (uint32_t wait_ms = 0U; wait_ms < 1000U; ++wait_ms) {
        uim_zephyr_runtime_get_stats(&runtime_stats);
        if (runtime_stats.immediate_work_polls != 0U) break;
        k_sleep(K_MSEC(1));
      }
      if (runtime_stats.immediate_work_polls == 0U) return 1;
    }
    if (uim_zephyr_runtime_request_stop() != 0) return 1;
    printk("UIM_ZEPHYR_OWNER_STARTED generation=%llu\n",
           (unsigned long long)generation);
    if (uim_zephyr_runtime_join(K_SECONDS(5), &status) != 0 || status != UIM_OK)
      return 2;
    uim_zephyr_runtime_get_stats(&runtime_stats);
    if (dispatch_run) {
      if (atomic_get(&transport_dispatch_count) < 2 ||
          atomic_get(&transport_wrong_thread) != 0 ||
          atomic_get(&transport_wrong_runtime) != 0 ||
          atomic_get(&transport_wrong_budget) != 0 ||
          atomic_get(&transport_processed) != atomic_get(&transport_expected) ||
          atomic_get(&transport_rejected) < 2 ||
          atomic_get(&transport_producer_wake_errors) != 0 ||
          runtime_stats.transport_wakes !=
              (uint32_t)(1 + atomic_get(&transport_producer_wakes)) ||
          runtime_stats.stale_transport_wakes != 1U ||
          runtime_stats.transport_dispatches == 0U ||
          runtime_stats.transport_immediate_iterations == 0U ||
          runtime_stats.transport_followup_polls !=
              runtime_stats.transport_immediate_iterations) return 4;
      {
        const uint32_t dispatches_after_join = runtime_stats.transport_dispatches;
        k_sleep(K_MSEC(2));
        uim_zephyr_runtime_get_stats(&runtime_stats);
        if (runtime_stats.transport_dispatches != dispatches_after_join) return 4;
      }
      printk("UIM_ZEPHYR_TRANSPORT_DISPATCH_OK run=%u budget=3 owner_only=1 processed=%u rejected=%u immediate=%u followup_polls=%u dispatches=%u wakes=%u stale=1\n",
             run + 1U, (unsigned int)atomic_get(&transport_processed),
             (unsigned int)atomic_get(&transport_rejected),
             runtime_stats.transport_immediate_iterations,
             runtime_stats.transport_followup_polls,
             runtime_stats.transport_dispatches, runtime_stats.transport_wakes);
    }
    uim_zephyr_pool_get_stats(&uim_core_pool, &stats);
    if (stats.allocation_count != 0U || stats.committed_bytes != 0U) return 3;
    if (run == 0U) {
      if (last_runtime_stats.queue_full != 1U ||
          last_runtime_stats.stale_generation_callbacks !=
              CONFIG_UIM_ZEPHYR_EVENT_CAPACITY ||
          last_runtime_stats.provider_timeouts < 2U ||
          last_runtime_stats.poll_count < 2U ||
          last_runtime_stats.immediate_work_polls == 0U) return 4;
      previous_generation = generation;
    }
    else if (last_runtime_stats.stale_generation_callbacks == 0U ||
             last_runtime_stats.rejected_completions == 0U) return 4;
    printk("UIM_ZEPHYR_LIFECYCLE_OK run=%u generation=%llu pool_live=%u\n",
           run + 1U, (unsigned long long)generation,
           (unsigned int)stats.allocation_count);
  }
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  if (!exercise_udp_send_failure_repeat(&config, 30U)) return 12;
  if (!exercise_udp_rx_close_repeats(30U)) return 13;
  if (!exercise_udp_rx_timeout_retries(30U)) return 14;
  if (!exercise_udp_generation_isolation(&config)) return 15;
  atomic_set(&udp_resource_capture, 1);
#endif
  if (uim_zephyr_udp_locator_ipv4(UINT32_C(0x7f000001), 42422U) == 0U ||
      uim_zephyr_udp_locator_ipv4(UINT32_C(0x7f000001), 0U) != 0U ||
      uim_zephyr_udp_open(&udp_adapter, UINT32_C(0x7f000001), 0U) != -EINVAL) {
    return 7;
  }
  {
    const int adapter_open_status =
        uim_zephyr_udp_open(&udp_adapter, UINT32_C(0x7f000001), 42422U);
    if (adapter_open_status != 0) {
      printk("UIM_ZEPHYR_UDP_ADAPTER_OPEN_FAIL status=%d\n",
             adapter_open_status);
      return 7;
    }
    if (uim_zephyr_udp_set_time_domain(&udp_adapter,
                                       config.runtime.time_domain_id) != 0) {
      (void)uim_zephyr_udp_close(&udp_adapter);
      return 7;
    }
    const int peer_status = udp_peer_start();
    if (peer_status != 0) {
      printk("UIM_ZEPHYR_UDP_PEER_OPEN_FAIL status=%d errno=%d\n",
             peer_status, errno);
      (void)uim_zephyr_udp_close(&udp_adapter);
      return 7;
    }
  }
  atomic_clear(&udp_loopback_done);
  atomic_clear(&udp_loopback_failed);
  config.prepare = uim_zephyr_udp_prepare;
  config.started = udp_loopback_started;
  config.provider_request = NULL;
  config.provider_cancel = NULL;
  config.provider_timeout = NULL;
  config.completion = NULL;
  config.stopped = owner_stopped;
  config.transport_service = udp_loopback_service;
  config.context = &udp_adapter;
  if (uim_zephyr_runtime_start(&config, &generation) != 0) {
    (void)uim_zephyr_udp_close(&udp_adapter);
    return 8;
  }
  for (uint32_t wait_ms = 0U; wait_ms < 5000U &&
                               atomic_get(&udp_loopback_done) == 0 &&
                               atomic_get(&udp_loopback_failed) == 0;
       ++wait_ms) k_sleep(K_MSEC(1));
  if (atomic_get(&udp_loopback_done) == 0) {
    uim_zephyr_udp_stats_t pending_stats;
    uim_zephyr_udp_get_stats(&udp_adapter, &pending_stats);
    printk("UIM_ZEPHYR_UDP_TIMEOUT failed=%d sent=%u rx=%u queued=%u delivered=%u rejected=%u errors=%u wakes=%u polls=%u poll_errors=%u recv_errors=%u rx_iterations=%u rx_started=%u\n",
           (int)atomic_get(&udp_loopback_failed), pending_stats.sent_to_socket,
           pending_stats.received_datagrams, pending_stats.queued_frames,
           pending_stats.delivered_frames, pending_stats.rejected_frames,
           pending_stats.send_errors, pending_stats.wake_errors,
           pending_stats.receive_poll_ready,
           pending_stats.receive_poll_errors, pending_stats.receive_errors,
           pending_stats.receiver_iterations, pending_stats.receiver_started);
    (void)uim_zephyr_runtime_request_stop();
  }
  if (uim_zephyr_runtime_join(K_SECONDS(5), &status) != 0 || status != UIM_OK) {
    (void)udp_peer_stop();
    (void)uim_zephyr_udp_close(&udp_adapter);
    return 9;
  }
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  if (resource_owner_stack_status == 0) {
    uim_zephyr_pool_stats_t resource_pool_stats;
    printk("UIM_RESOURCE_THREAD role=owner stack_bytes=%zu used_bytes=%zu unused_bytes=%zu\n",
           resource_owner_stack_size, resource_owner_stack_used,
           resource_owner_stack_size - resource_owner_stack_used);
    snprintk(resource_udp_rx_name, sizeof(resource_udp_rx_name), "uim_udp_rx");
    resource_udp_rx_matches = 0U;
    resource_stack_match_active = 1;
    thread_analyzer_run(resource_stack_callback);
    resource_stack_match_active = 0;
    printk("UIM_RESOURCE_RX_ROLE_MAP name=%s matches=%u status=%s\n",
           resource_udp_rx_name, (unsigned int)resource_udp_rx_matches,
           resource_udp_rx_matches == 1U ? "PASS" : "FAIL");
    uim_zephyr_pool_get_stats(&uim_core_pool, &resource_pool_stats);
    printk("UIM_RESOURCE_CORE_POOL capacity_bytes=%u peak_bytes=%u live_bytes=%u allocations_peak=%u\n",
           (unsigned int)CONFIG_UIM_CORE_HEAP_SIZE,
           (unsigned int)resource_pool_stats.peak_bytes,
           (unsigned int)resource_pool_stats.committed_bytes,
           (unsigned int)resource_pool_stats.peak_allocation_count);
    printk("UIM_RESOURCE_CAPTURE_DONE\n");
  }
#endif
  {
    uim_zephyr_udp_stats_t stats;
    const int peer_stop_status = udp_peer_stop();
    const int adapter_close_status = uim_zephyr_udp_close(&udp_adapter);
    /* Close joins the RX worker; read send counters only after its final
     * in-flight send has returned and updated them. */
    uim_zephyr_udp_get_stats(&udp_adapter, &stats);
    if (peer_stop_status != 0 || adapter_close_status != 0 ||
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
        resource_udp_rx_matches != 1U ||
#endif
        atomic_get(&udp_loopback_done) == 0 ||
        atomic_get(&udp_loopback_failed) != 0 || stats.sent_to_socket != 1U ||
        atomic_get(&udp_peer_received) == 0 ||
        atomic_get(&udp_peer_reply_sent) == 0 || stats.received_datagrams != 1U ||
        stats.delivered_frames != 1U ||
        stats.send_errors != 0U || stats.wake_errors != 0U) {
      printk("UIM_ZEPHYR_UDP_RESULT_FAIL peer_stop=%d adapter_close=%d done=%d failed=%d tx=%u peer_rx=%d send_errors=%u wake_errors=%u\n",
             peer_stop_status, adapter_close_status,
             (int)atomic_get(&udp_loopback_done),
             (int)atomic_get(&udp_loopback_failed), stats.sent_to_socket,
             (int)atomic_get(&udp_peer_received), stats.send_errors,
             stats.wake_errors);
      return 10;
    }
    printk("UIM_ZEPHYR_UDP_BIDIRECTIONAL_OK tx=%u peer_rx=%u peer_tx=%u rx=%u delivered=%u core_rx=1\n",
           stats.sent_to_socket, (unsigned int)atomic_get(&udp_peer_received),
           (unsigned int)atomic_get(&udp_peer_reply_sent),
           stats.received_datagrams, stats.delivered_frames);
  }
  if (!exercise_udp_queue_full()) return 11;
#if defined(CONFIG_UIM_ZEPHYR_UDP_IPV6) && CONFIG_UIM_ZEPHYR_UDP_IPV6
  if (!exercise_ipv6_core_e2e(&config, &generation)) return 16;
#else
  printk("UIM_IPV6_E2E_NOT_CONFIGURED\n");
#endif
#if defined(UIM_WP3_C1_A1_TEST_HOOKS)
  {
    uint32_t rx_peak = 0U;
    uint32_t tx_peak = 0U;
    wp3_c1_a1_test_get_queue_peaks(&rx_peak, &tx_peak);
    printk("UIM_RESOURCE_QUEUES rx_capacity=%u rx_peak=%u tx_capacity=%u tx_peak=%u\n",
           (unsigned int)CONFIG_UIM_ZEPHYR_UDP_RX_QUEUE_CAPACITY, rx_peak,
           (unsigned int)CONFIG_UIM_ZEPHYR_UDP_RX_QUEUE_CAPACITY, tx_peak);
    wp3_c1_a3_test_network_snapshot("shutdown_complete");
  }
#endif
  return 0;
}
