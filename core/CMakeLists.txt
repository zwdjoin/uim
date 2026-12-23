if(NOT DEFINED UIM_CRYPTO_BACKEND)
  set(UIM_CRYPTO_BACKEND "OPENSSL")
endif()
if(NOT UIM_CRYPTO_BACKEND STREQUAL "OPENSSL" AND
   NOT UIM_CRYPTO_BACKEND STREQUAL "MCU")
  message(FATAL_ERROR "UIM_CRYPTO_BACKEND must be OPENSSL or MCU")
endif()
if(UIM_CRYPTO_BACKEND STREQUAL "OPENSSL")
  find_package(OpenSSL 1.1.1 REQUIRED COMPONENTS Crypto)
  set(_uim_crypto_sources runtime/crypto_openssl.c)
  set(_uim_crypto_libraries OpenSSL::Crypto)
else()
  include(FetchContent)
  FetchContent_Declare(uim_monocypher
    GIT_REPOSITORY https://github.com/LoupVaillant/Monocypher.git
    GIT_TAG ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f)
  FetchContent_MakeAvailable(uim_monocypher)
  FetchContent_Declare(uim_tf_psa_crypto
    GIT_REPOSITORY https://github.com/Mbed-TLS/TF-PSA-Crypto.git
    GIT_TAG 6315e1554bc28fddeb1d8ef7646fc06a5da6aa8e
    GIT_SUBMODULES_RECURSE TRUE)
  set(TF_PSA_CRYPTO_CONFIG_FILE
      "${CMAKE_CURRENT_SOURCE_DIR}/runtime/tf_psa_crypto_config.h" CACHE FILEPATH "" FORCE)
  set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
  set(GEN_FILES ON CACHE BOOL "" FORCE)
  set(USE_STATIC_TF_PSA_CRYPTO_LIBRARY ON CACHE BOOL "" FORCE)
  set(USE_SHARED_TF_PSA_CRYPTO_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(uim_tf_psa_crypto)
  set(_uim_monocypher_root ${uim_monocypher_SOURCE_DIR})
  set(_uim_crypto_sources runtime/crypto_monocypher.c
      ${_uim_monocypher_root}/src/monocypher.c
      ${_uim_monocypher_root}/src/optional/monocypher-ed25519.c)
  if(NOT EXISTS "${_uim_monocypher_root}/src/optional/monocypher-ed25519.c")
    message(FATAL_ERROR "Pinned Monocypher RFC 8032 source is missing")
  endif()
  set(_uim_crypto_libraries tfpsacrypto)
endif()
add_library(uim_core STATIC runtime/device.c runtime/memory.c runtime/event_queue.c runtime/handle.c runtime/timer.c runtime/operation.c runtime/provider_source.c runtime/provider_registry.c runtime/messaging.c runtime/identity.c runtime/remote_capability.c runtime/resource.c runtime/routing.c runtime/task_manager.c capability/capability_registry.c runtime/poll.c runtime/core_runtime.c)
target_sources(uim_core PRIVATE ${_uim_crypto_sources})
if(DEFINED UIM_REPOSITORY_ROOT)
  set(_uim_public_include_root "${UIM_REPOSITORY_ROOT}/include")
else()
  set(_uim_public_include_root "${PROJECT_SOURCE_DIR}/include")
endif()
target_include_directories(uim_core
  PUBLIC ${_uim_public_include_root}
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/runtime
          ${CMAKE_CURRENT_SOURCE_DIR}/capability)
if(UIM_CRYPTO_BACKEND STREQUAL "MCU")
  target_include_directories(uim_core PRIVATE
    ${_uim_monocypher_root}/src
    ${_uim_monocypher_root}/src/optional
    ${uim_tf_psa_crypto_SOURCE_DIR}/include)
endif()
target_link_libraries(uim_core PUBLIC uim_contracts PRIVATE ${_uim_crypto_libraries})
if("c_std_11" IN_LIST CMAKE_C_COMPILE_FEATURES)
  target_compile_features(uim_core PUBLIC c_std_11)
else()
  # Zephyr's cross toolchain may omit CMake's feature table even though the
  # compiler supports C11. Keep the Core language contract explicit without
  # making CMake reject that valid toolchain during feature negotiation.
  set_target_properties(uim_core PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
endif()
