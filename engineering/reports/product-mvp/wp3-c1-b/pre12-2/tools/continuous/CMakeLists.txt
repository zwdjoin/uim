cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED UIM_ROOT)
  message(FATAL_ERROR "Pass UIM_ROOT")
endif()
list(APPEND ZEPHYR_EXTRA_MODULES "${UIM_ROOT}/platforms/zephyr")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(c1b_continuous)
set(C1B_ROLE A CACHE STRING "A or B")
set(C1B_PAYLOAD_SIZE 0 CACHE STRING "Payload bytes")
set(C1B_EXCHANGE_COUNT 20 CACHE STRING "Round trips")
if(NOT C1B_ROLE MATCHES "^[AB]$")
  message(FATAL_ERROR "Invalid role")
endif()
target_compile_definitions(app PRIVATE C1B_ROLE_${C1B_ROLE}=1
  C1B_PAYLOAD_SIZE=${C1B_PAYLOAD_SIZE} C1B_EXCHANGE_COUNT=${C1B_EXCHANGE_COUNT} C1B_COMBINED=1)
target_sources(app PRIVATE src/main.c
  ${UIM_ROOT}/tests/platforms/zephyr/c1b_diagnostics/wireless/src/resources.c
  ${UIM_ROOT}/tests/platforms/zephyr/c1b_diagnostics/wireless/src/pre12_ack_probe.c
  ${UIM_ROOT}/platforms/zephyr/src/clock.c
  ${UIM_ROOT}/platforms/zephyr/src/runtime.c
  ${UIM_ROOT}/platforms/zephyr/src/udp_endpoint.c
  ${UIM_ROOT}/platforms/zephyr/src/udp.c)
target_link_libraries(app PRIVATE uim_core)

target_include_directories(app PRIVATE ${ZEPHYR_BASE}/subsys/net/ip)
