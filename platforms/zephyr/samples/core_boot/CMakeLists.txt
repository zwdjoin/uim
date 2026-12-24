cmake_minimum_required(VERSION 3.20.0)
if(NOT DEFINED UIM_ROOT)
  get_filename_component(UIM_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
endif()
list(APPEND ZEPHYR_EXTRA_MODULES "${UIM_ROOT}/platforms/zephyr")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(uim_core_boot LANGUAGES C)

target_sources(app PRIVATE src/main.c
  ${UIM_ROOT}/platforms/zephyr/src/clock.c
  ${UIM_ROOT}/platforms/zephyr/src/runtime.c
  ${UIM_ROOT}/platforms/zephyr/src/udp.c)
target_link_libraries(app PRIVATE uim_core)
set_target_properties(app PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF)
