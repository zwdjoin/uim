cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(c1b_radio_probe)
set(C1B_ROLE A CACHE STRING "A or B")
if(C1B_ROLE STREQUAL "A")
  target_compile_definitions(app PRIVATE CONFIG_UIM_WP3A_ROLE_A=1)
elseif(C1B_ROLE STREQUAL "B")
  target_compile_definitions(app PRIVATE CONFIG_UIM_WP3A_ROLE_B=1)
else()
  message(FATAL_ERROR "C1B_ROLE must be A or B")
endif()
target_compile_definitions(app PRIVATE CONFIG_UIM_WP3A_ACK_REQUEST=1)
target_sources(app PRIVATE src/probe.c src/radio_trace.c)
target_include_directories(app PRIVATE
  ${ZEPHYR_BASE}/../modules/hal/nordic/drivers/nrf_802154/common/include)
foreach(symbol main nrf_802154_ack_generator_create nrf_802154_trx_transmit_ack
        nrf_802154_trx_transmit_ack_started nrf_802154_trx_transmit_ack_transmitted
        nrf_802154_trx_transmit_frame nrf_802154_trx_transmit_frame_started
        nrf_802154_trx_transmit_frame_transmitted nrf_802154_trx_transmit_frame_ccaidle
        nrf_802154_trx_transmit_frame_ccabusy nrf_802154_trx_receive_ack_started
        nrf_802154_trx_receive_ack_received nrf_802154_trx_receive_ack_crcerror
        nrf_802154_core_ack_timeout_handle nrf_802154_notify_cca
        ieee802154_wait_for_clear_channel z_impl_k_busy_wait nrf_802154_notify_transmitted
        nrf_802154_notify_transmit_failed nrf_802154_notify_received)
  zephyr_link_libraries(-Wl,--wrap=${symbol})
endforeach()
