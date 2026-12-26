cmake_minimum_required(VERSION 3.20.0)
if(NOT DEFINED UIM_ROOT)
  message(FATAL_ERROR "Pass UIM_ROOT")
endif()
list(APPEND ZEPHYR_EXTRA_MODULES "${UIM_ROOT}/platforms/zephyr")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(c1b_core_udp)
option(C1B_FAULT "Use the test-only socket failure fixture" OFF)
if(C1B_FAULT)
  target_sources(app PRIVATE src/fault.c)
else()
  target_sources(app PRIVATE ${UIM_ROOT}/platforms/zephyr/samples/core_boot/src/main.c)
endif()
target_sources(app PRIVATE
  ${UIM_ROOT}/platforms/zephyr/src/clock.c
  ${UIM_ROOT}/platforms/zephyr/src/runtime.c
  ${UIM_ROOT}/platforms/zephyr/src/udp_endpoint.c
  ${UIM_ROOT}/platforms/zephyr/src/udp.c)
target_link_libraries(app PRIVATE uim_core)
option(C1B_TRACE "Enable test-only trace wrappers" ON)
if(C1B_TRACE)
  target_sources(app PRIVATE src/trace.c)
  foreach(symbol main uim_core_runtime_message_send
          uim_core_runtime_message_deliver_at uim_core_runtime_message_receive
          z_impl_zsock_sendto z_impl_zsock_recvfrom)
    zephyr_link_libraries(-Wl,--wrap=${symbol})
  endforeach()
endif()
