cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(c1b_multinode)
target_sources(app PRIVATE src/main.c)
target_include_directories(app PRIVATE ${ZEPHYR_BASE}/subsys/net/ip)
option(C1B_MULTI_ONE_WAY "Use a single sender and a passive receiver" OFF)
if(C1B_MULTI_ONE_WAY)
  target_compile_definitions(app PRIVATE C1B_MULTI_ONE_WAY=1)
endif()

option(C1B_MULTI_RX_THREAD "Drain UDP receive on a separate test thread" OFF)
if(C1B_MULTI_RX_THREAD)
  target_compile_definitions(app PRIVATE C1B_MULTI_RX_THREAD=1)
endif()

option(C1B_MULTI_GLOBAL_WINDOW "Use the shared observation deadline" OFF)
if(C1B_MULTI_GLOBAL_WINDOW)
  target_compile_definitions(app PRIVATE C1B_MULTI_GLOBAL_WINDOW=1)
endif()

option(C1B_REQUEST_TRACE "Dump fixed-size driver request trace" OFF)
if(C1B_REQUEST_TRACE)
  target_compile_definitions(app PRIVATE C1B_REQUEST_TRACE=1)
endif()

option(C1B_MAC_COUNTS "Observe MAC results and stage durations" OFF)
if(C1B_MAC_COUNTS)
  target_sources(app PRIVATE src/mac_counts.c)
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

option(C1B_NET_STATS "Collect test-only IPv6 and UDP statistics" OFF)
if(C1B_NET_STATS)
  target_compile_definitions(app PRIVATE C1B_NET_STATS=1)
endif()

option(C1B_REASS_TRACE "Observe test-only 6LoWPAN reassembly verdicts" OFF)
if(C1B_REASS_TRACE)
  target_sources(app PRIVATE src/reass_trace.c)
  target_compile_definitions(app PRIVATE C1B_REASS_TRACE=1)
  zephyr_link_libraries(-Wl,--wrap=ieee802154_6lo_reassemble)
endif()
