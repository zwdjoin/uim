cmake_minimum_required(VERSION 3.20)
project(UIMCorePlatformDemo VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
include(CTest)

get_filename_component(UIM_REPOSITORY_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

add_library(uim_contracts INTERFACE)
target_include_directories(uim_contracts
  INTERFACE "${UIM_REPOSITORY_ROOT}/include")
set(UIM_REPOSITORY_ROOT "${UIM_REPOSITORY_ROOT}" CACHE INTERNAL
  "UIM repository root for standalone Core builds")
add_subdirectory("${UIM_REPOSITORY_ROOT}/core" "${CMAKE_CURRENT_BINARY_DIR}/core")

add_executable(uim_core_platform_demo main.c)
target_link_libraries(uim_core_platform_demo PRIVATE uim_core)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(uim_core_platform_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()

if(BUILD_TESTING)
  add_test(NAME core_platform_adapter_smoke COMMAND uim_core_platform_demo)
endif()
