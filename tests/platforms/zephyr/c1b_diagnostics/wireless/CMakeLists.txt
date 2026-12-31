cmake_minimum_required(VERSION 3.20.0)
if(NOT DEFINED UIM_ROOT)
  message(FATAL_ERROR "Pass UIM_ROOT")
endif()
list(APPEND ZEPHYR_EXTRA_MODULES "${UIM_ROOT}/platforms/zephyr")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(c1b_wireless)
set(C1B_ROLE A CACHE STRING "A or B")
if(NOT C1B_ROLE MATCHES "^[AB]$")
  message(FATAL_ERROR "C1B_ROLE must be A or B")
endif()
set(C1B_PAYLOAD_SIZE 128 CACHE STRING "Diagnostic payload size")
target_compile_definitions(app PRIVATE C1B_PAYLOAD_SIZE=${C1B_PAYLOAD_SIZE} C1B_ROLE_${C1B_ROLE}=1 C1B_COMBINED=1)
option(C1B_SIMULTANEOUS "Request transmission on both nodes" OFF)
option(C1B_REVERSE "Start the exchange on node B" OFF)
if(C1B_REVERSE)
  target_compile_definitions(app PRIVATE C1B_REVERSE=1)
endif()
if(C1B_SIMULTANEOUS)
  target_compile_definitions(app PRIVATE C1B_SIMULTANEOUS=1)
endif()
option(C1B_FRAG_OBSERVE "Observe fragment reassembly in test firmware" OFF)
if(C1B_FRAG_OBSERVE)
  target_sources(app PRIVATE src/frag_trace.c)
  target_compile_definitions(app PRIVATE C1B_FRAG_OBSERVE=1)
  zephyr_link_libraries(-Wl,--wrap=ieee802154_6lo_reassemble)
endif()
target_sources(app PRIVATE src/main.c src/resources.c src/pre12_ack_probe.c
  ${UIM_ROOT}/platforms/zephyr/src/clock.c
  ${UIM_ROOT}/platforms/zephyr/src/runtime.c
  ${UIM_ROOT}/platforms/zephyr/src/udp_endpoint.c
  ${UIM_ROOT}/platforms/zephyr/src/udp.c)
target_link_libraries(app PRIVATE uim_core)
target_include_directories(app PRIVATE
  ${ZEPHYR_BASE}/../modules/hal/nordic/drivers/nrf_802154/common/include)
option(C1B_TRACE "Enable test-only diagnostic wrappers" ON)
option(C1B_CAUSAL_OBSERVE "Use compact causal radio trace in test images" OFF)
if(C1B_TRACE)
  if(C1B_CAUSAL_OBSERVE)
    target_sources(app PRIVATE ../radio_probe/src/causal_radio.c)
    target_compile_definitions(app PRIVATE C1B_CAUSAL_OBSERVE=1)
    zephyr_link_libraries(-Wl,--wrap=nrf_802154_transmit_raw)
  else()
    target_sources(app PRIVATE ../radio_probe/src/radio_trace.c)
  endif()
  target_sources(app PRIVATE ../core_udp/src/trace.c src/frag_trace.c)
foreach(symbol ieee802154_6lo_reassemble main uim_core_runtime_message_send uim_core_runtime_message_deliver_at
        uim_core_runtime_message_receive z_impl_zsock_sendto z_impl_zsock_recvfrom
        nrf_802154_ack_generator_create nrf_802154_trx_transmit_ack
        nrf_802154_trx_transmit_ack_started nrf_802154_trx_transmit_ack_transmitted
        nrf_802154_trx_transmit_frame nrf_802154_trx_transmit_frame_started
        nrf_802154_trx_transmit_frame_transmitted nrf_802154_trx_transmit_frame_ccaidle
        nrf_802154_trx_transmit_frame_ccabusy nrf_802154_trx_receive_ack_started
        nrf_802154_trx_receive_ack_received nrf_802154_trx_receive_ack_crcerror
        nrf_802154_core_ack_timeout_handle nrf_802154_notify_cca
        ieee802154_wait_for_clear_channel z_impl_k_busy_wait
        nrf_802154_notify_transmitted nrf_802154_notify_transmit_failed nrf_802154_notify_received)
  zephyr_link_libraries(-Wl,--wrap=${symbol})
endforeach()
endif()

target_include_directories(app PRIVATE ${ZEPHYR_BASE}/subsys/net/ip)

option(C1B_TX_OBSERVE "Observe Nordic TX completion callbacks in test firmware" OFF)
if(C1B_TX_OBSERVE)
  target_sources(app PRIVATE src/tx_observe.c)
  target_compile_definitions(app PRIVATE C1B_TX_OBSERVE=1)
  zephyr_link_libraries(-Wl,--wrap=nrf_802154_notify_transmitted
                       -Wl,--wrap=nrf_802154_notify_transmit_failed
                       -Wl,--wrap=net_ipv6_prepare_for_send
                       -Wl,--wrap=ieee802154_6lo_encode_pkt
                       -Wl,--wrap=ieee802154_6lo_fragment
                       -Wl,--wrap=nrf_802154_transmit_csma_ca_raw
                       -Wl,--wrap=ieee802154_wait_for_clear_channel)
endif()

option(C1B_MAC_OBSERVE "Record experimental MAC events" OFF)
option(C1B_MAC_HOOK_ONLY "Record only Zephyr L2 callbacks without HAL wrappers" OFF)
option(C1B_CCA_HOOKS_ONLY "Observe CCA callbacks without wrapping raw TX" OFF)
if(C1B_MAC_OBSERVE)
  target_sources(app PRIVATE src/mac_observe.c)
  target_compile_definitions(app PRIVATE C1B_MAC_OBSERVE=1)
  if(C1B_CCA_HOOKS_ONLY)
    target_compile_definitions(app PRIVATE C1B_CCA_HOOKS_ONLY=1)
  endif()
  if(C1B_CCA_HOOKS_ONLY OR NOT C1B_MAC_HOOK_ONLY)
    zephyr_link_libraries(-Wl,--wrap=nrf_802154_cca
                         -Wl,--wrap=nrf_802154_cca_done
                         -Wl,--wrap=nrf_802154_cca_failed)
    if(NOT C1B_CAUSAL_OBSERVE AND NOT C1B_CCA_HOOKS_ONLY)
      zephyr_link_libraries(-Wl,--wrap=nrf_802154_transmit_raw)
    endif()
  endif()
endif()

option(C1B_RX_PATH "Observe test firmware RX pipeline" OFF)
if(C1B_RX_PATH)
  if(NOT C1B_MAC_OBSERVE)
    message(FATAL_ERROR "C1B_RX_PATH requires C1B_MAC_OBSERVE")
  endif()
  target_sources(app PRIVATE src/rx_path_observe.c)
  foreach(symbol net_recv_data net_if_recv_data net_ipv6_input net_conn_input
                 net_if_ipv6_addr_lookup net_if_ipv6_addr_add)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()

option(C1B_READY_BARRIER "Wait for both initialized test nodes" OFF)
if(C1B_READY_BARRIER)
  target_compile_definitions(app PRIVATE C1B_READY_BARRIER=1)
endif()

option(C1B_CONCURRENT_CONTINUOUS "Exchange 20 frames in each direction" OFF)
if(C1B_CONCURRENT_CONTINUOUS)
  if(NOT C1B_SIMULTANEOUS AND NOT C1B_PERF_ALTERNATING)
    message(FATAL_ERROR "Continuous mode requires simultaneous or alternating mode")
  endif()
  target_compile_definitions(app PRIVATE C1B_CONCURRENT_CONTINUOUS=1)
endif()

option(C1B_TRACE_WINDOW "Capture a bounded diagnostic window during continuous tests" OFF)
if(C1B_TRACE_WINDOW)
  if(NOT C1B_CONCURRENT_CONTINUOUS OR NOT C1B_MAC_OBSERVE)
    message(FATAL_ERROR "Trace window requires continuous mode and MAC observation")
  endif()
  target_compile_definitions(app PRIVATE C1B_TRACE_WINDOW=1)
endif()

option(C1B_PERF "Record bounded application timing and scheduler usage" OFF)
option(C1B_PERF_ALTERNATING "Use a single initiator for continuous exchanges" OFF)
if(C1B_PERF)
  target_sources(app PRIVATE src/perf.c)
  target_compile_definitions(app PRIVATE C1B_PERF=1)
  if(C1B_PERF_ALTERNATING)
    target_compile_definitions(app PRIVATE C1B_PERF_ALTERNATING=1)
  endif()
endif()

option(C1B_CCA_CAUSAL "Observe the synchronous Nordic CCA rejection path" OFF)
if(C1B_CCA_CAUSAL)
  target_sources(app PRIVATE src/cca_causal.c)
  list(GET ZEPHYR_MODULES 0 C1B_NORDIC_MODULE)
  target_include_directories(app PRIVATE ${C1B_NORDIC_MODULE}/drivers/nrf_802154/driver/src)
  target_compile_definitions(app PRIVATE C1B_CCA_CAUSAL=1)
  foreach(symbol nrf_802154_cca nrf_802154_critical_section_enter
                 nrf_802154_core_hooks_terminate nrf_802154_trx_psdu_is_being_received
                 ieee802154_wait_for_clear_channel)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()

option(C1B_STAGE_TIMING "Observe local MAC stage durations in test firmware" OFF)
if(C1B_STAGE_TIMING)
  target_sources(app PRIVATE src/stage_timing.c)
  target_compile_definitions(app PRIVATE C1B_STAGE_TIMING=1)
  foreach(symbol ieee802154_wait_for_clear_channel z_impl_k_sleep z_impl_k_busy_wait
                 nrf_802154_cca nrf_802154_cca_done nrf_802154_cca_failed
                 nrf_802154_transmit_raw nrf_802154_trx_transmit_frame_started
                 nrf_802154_trx_transmit_frame_transmitted nrf_802154_trx_receive_ack_received
                 nrf_802154_core_ack_timeout_handle ieee802154_6lo_reassemble sys_clock_announce)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()

option(C1B_BACKOFF_RANDOM "Record random draws within the channel access call" OFF)
if(C1B_BACKOFF_RANDOM)
  if(NOT C1B_STAGE_TIMING)
    message(FATAL_ERROR "C1B_BACKOFF_RANDOM requires stage timing")
  endif()
  target_compile_definitions(app PRIVATE C1B_BACKOFF_RANDOM=1)
  zephyr_link_libraries(-Wl,--wrap=z_impl_sys_rand_get)
endif()

option(C1B_PACKET_STAGE "Observe frame hashes and TX failures in stage timing" OFF)
if(C1B_PACKET_STAGE)
  if(NOT C1B_STAGE_TIMING)
    message(FATAL_ERROR "C1B_PACKET_STAGE requires stage timing")
  endif()
  target_compile_definitions(app PRIVATE C1B_PACKET_STAGE=1)
  foreach(symbol nrf_802154_notify_transmitted nrf_802154_notify_transmit_failed nrf_802154_notify_received)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()

option(C1B_CONTENTION_TRACE "Observe experimental per-interface feedback" OFF)
if(C1B_CONTENTION_TRACE)
  target_sources(app PRIVATE src/contention_trace.c)
  target_compile_definitions(app PRIVATE C1B_CONTENTION_TRACE=1)
  zephyr_link_libraries(-Wl,--wrap=ieee802154_csma_ca_tx)
endif()

option(C1B_MAC_COUNTS "Observe test-only MAC counts" OFF)
if(C1B_MAC_COUNTS)
  target_sources(app PRIVATE ../multinode/src/mac_counts.c)
  target_compile_definitions(app PRIVATE C1B_MAC_COUNTS=1)
  foreach(symbol nrf_802154_transmit_raw nrf_802154_notify_transmit_failed
      nrf_802154_trx_transmit_frame_ccastarted nrf_802154_trx_transmit_frame_ccaidle
      nrf_802154_trx_transmit_frame_ccabusy nrf_802154_trx_transmit_frame_started
      nrf_802154_trx_transmit_frame_transmitted nrf_802154_trx_receive_ack_received
      nrf_802154_core_ack_timeout_handle ieee802154_csma_ca_tx
      z_impl_k_sleep z_impl_k_busy_wait)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()

option(C1B_SCHED_CAUSES "Observe Nordic core transmit decision stages in test firmware" OFF)
if(C1B_SCHED_CAUSES)
  foreach(module_dir IN LISTS ZEPHYR_MODULES)
    if(EXISTS "${module_dir}/drivers/nrf_802154/common/include/nrf_802154_types.h")
      set(nrf_802154_dir "${module_dir}/drivers/nrf_802154")
    endif()
  endforeach()
  if(NOT nrf_802154_dir)
    message(FATAL_ERROR "Nordic 802.15.4 source module not found")
  endif()
  target_include_directories(app PRIVATE
    "${nrf_802154_dir}/common/include" "${nrf_802154_dir}/driver/src"
    "${nrf_802154_dir}/sl/include")
  target_sources(app PRIVATE src/sched_causes.c)
  target_compile_definitions(app PRIVATE C1B_SCHED_CAUSES=1)
  foreach(symbol nrf_802154_core_transmit nrf_802154_critical_section_enter
      nrf_802154_core_hooks_pre_transmission nrf_802154_core_hooks_terminate
      nrf_802154_core_hooks_tx_setup)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()
