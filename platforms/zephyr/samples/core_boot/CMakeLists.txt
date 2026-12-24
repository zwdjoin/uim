cmake_minimum_required(VERSION 3.20.0)
if(NOT DEFINED UIM_ROOT)
  get_filename_component(UIM_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
endif()
list(APPEND ZEPHYR_EXTRA_MODULES "${UIM_ROOT}/platforms/zephyr")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(uim_core_boot LANGUAGES C)

option(UIM_WP3_C1_A1_TEST_HOOKS
  "Enable WP3-C1-A.1 UDP failure/race injection in this test image" OFF)

target_sources(app PRIVATE src/main.c
  ${UIM_ROOT}/platforms/zephyr/src/clock.c
  ${UIM_ROOT}/platforms/zephyr/src/runtime.c
  ${UIM_ROOT}/platforms/zephyr/src/udp_endpoint.c
  ${UIM_ROOT}/platforms/zephyr/src/udp.c)
target_link_libraries(app PRIVATE uim_core)
if(UIM_WP3_C1_A1_TEST_HOOKS)
  target_sources(app PRIVATE
    ${UIM_ROOT}/tests/platforms/zephyr/wp3_c1_a1_test_hooks.c)
  target_include_directories(app PRIVATE
    ${UIM_ROOT}/tests/platforms/zephyr)
  target_compile_definitions(app PRIVATE UIM_WP3_C1_A1_TEST_HOOKS=1)
endif()
set_target_properties(app PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF)
