find_package(OpenSSL 1.1.1 REQUIRED COMPONENTS Crypto)
add_library(uim_core STATIC runtime/device.c runtime/memory.c runtime/event_queue.c runtime/handle.c runtime/timer.c runtime/operation.c runtime/provider_source.c runtime/provider_registry.c runtime/messaging.c runtime/identity.c runtime/remote_capability.c runtime/resource.c runtime/routing.c runtime/task_manager.c capability/capability_registry.c runtime/poll.c runtime/core_runtime.c)
if(DEFINED UIM_REPOSITORY_ROOT)
  set(_uim_public_include_root "${UIM_REPOSITORY_ROOT}/include")
else()
  set(_uim_public_include_root "${PROJECT_SOURCE_DIR}/include")
endif()
target_include_directories(uim_core
  PUBLIC ${_uim_public_include_root}
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/runtime
          ${CMAKE_CURRENT_SOURCE_DIR}/capability)
target_link_libraries(uim_core PUBLIC uim_contracts OpenSSL::Crypto)
target_compile_features(uim_core PUBLIC c_std_11)
