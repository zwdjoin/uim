cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED UIM_REPOSITORY_ROOT)
  get_filename_component(UIM_REPOSITORY_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
endif()

if(NOT TARGET uim_contracts)
  add_library(uim_contracts INTERFACE)
  target_include_directories(uim_contracts
    INTERFACE "${UIM_REPOSITORY_ROOT}/include")
endif()

# The Zephyr application opts into this module, so MCU is explicit here.
# Core's public C ABI and crypto algorithms remain unchanged.
set(UIM_CRYPTO_BACKEND MCU)
add_subdirectory("${UIM_REPOSITORY_ROOT}/core"
                 "${CMAKE_CURRENT_BINARY_DIR}/uim_core")
target_sources(uim_core PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src/atomic_64.c")
target_sources(uim_core PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src/pool.c")
target_include_directories(uim_core PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_link_libraries(uim_core PRIVATE zephyr_interface)

# Cortex-M4 has no native 64-bit atomic instructions. The Core's relaxed
# identity counter is provided by atomic_64.c under a single-core IRQ lock.
zephyr_link_libraries(gcc)
