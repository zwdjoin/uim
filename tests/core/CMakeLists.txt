add_executable(test_core_lifecycle test_device_lifecycle.c)
target_link_libraries(test_core_lifecycle PRIVATE uim_core)
target_include_directories(test_core_lifecycle PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_lifecycle COMMAND test_core_lifecycle)

add_executable(test_core_memory test_memory.c)
target_link_libraries(test_core_memory PRIVATE uim_core)
target_include_directories(test_core_memory PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_memory COMMAND test_core_memory)

add_executable(test_zephyr_static_pool
  ${PROJECT_SOURCE_DIR}/tests/platforms/test_zephyr_pool.c
  ${PROJECT_SOURCE_DIR}/platforms/zephyr/src/pool.c)
target_include_directories(test_zephyr_static_pool PRIVATE
  ${PROJECT_SOURCE_DIR}/platforms/zephyr/include)
add_test(NAME zephyr_static_pool COMMAND test_zephyr_static_pool)

add_executable(test_zephyr_clock
  ${PROJECT_SOURCE_DIR}/tests/core/test_zephyr_clock.c
  ${PROJECT_SOURCE_DIR}/platforms/zephyr/src/clock.c)
target_include_directories(test_zephyr_clock PRIVATE
  ${PROJECT_SOURCE_DIR}/platforms/zephyr/include)
add_test(NAME zephyr_clock COMMAND test_zephyr_clock)

add_executable(test_core_abi_c test_abi_c.c)
target_link_libraries(test_core_abi_c PRIVATE uim_core)
add_test(NAME core_abi_c COMMAND test_core_abi_c)

add_library(test_core_abi_c_layout OBJECT test_abi_c.c)
target_compile_definitions(test_core_abi_c_layout PRIVATE UIM_ABI_LAYOUT_ONLY=1)
target_link_libraries(test_core_abi_c_layout PRIVATE uim_core)
add_executable(test_core_abi_cpp test_abi_cpp.cpp
  $<TARGET_OBJECTS:test_core_abi_c_layout>)
target_link_libraries(test_core_abi_cpp PRIVATE uim_core)
add_test(NAME core_abi_cpp COMMAND test_core_abi_cpp)

# Compile test-only overflow injection in a distinct object, never production.
add_executable(test_core_handle test_handle.c
  ${PROJECT_SOURCE_DIR}/core/runtime/handle.c)
target_compile_definitions(test_core_handle PRIVATE UIM_HANDLE_TESTING=1)
target_link_libraries(test_core_handle PRIVATE uim_core)
target_include_directories(test_core_handle PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_handle COMMAND test_core_handle)

# The sequence injection hook is absent from the production archive.
add_executable(test_core_event_queue test_event_queue.c
  ${PROJECT_SOURCE_DIR}/core/runtime/event_queue.c)
target_compile_definitions(test_core_event_queue PRIVATE UIM_EVENT_QUEUE_TESTING=1)
target_link_libraries(test_core_event_queue PRIVATE uim_core)
target_include_directories(test_core_event_queue PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_event_queue COMMAND test_core_event_queue)

# Timer overflow hooks are compiled into this test target only.
add_executable(test_core_timer test_timer.c
  ${PROJECT_SOURCE_DIR}/core/runtime/timer.c
  ${PROJECT_SOURCE_DIR}/core/runtime/event_queue.c)
target_compile_definitions(test_core_timer PRIVATE UIM_TIMER_TESTING=1 UIM_EVENT_QUEUE_TESTING=1)
target_link_libraries(test_core_timer PRIVATE uim_core)
target_include_directories(test_core_timer PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_timer COMMAND test_core_timer)

# Operation sequence injection is test-only and absent from the production archive.
add_executable(test_core_operation test_operation.c
  ${PROJECT_SOURCE_DIR}/core/runtime/operation.c)
target_compile_definitions(test_core_operation PRIVATE UIM_OPERATION_TESTING=1)
target_link_libraries(test_core_operation PRIVATE uim_core)
target_include_directories(test_core_operation PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_operation COMMAND test_core_operation)

# Poll tests compile timer/queue injection hooks only into this test executable.
add_executable(test_core_poll test_poll.c
  ${PROJECT_SOURCE_DIR}/core/runtime/timer.c
  ${PROJECT_SOURCE_DIR}/core/runtime/event_queue.c)
target_compile_definitions(test_core_poll PRIVATE
  UIM_TIMER_TESTING=1 UIM_EVENT_QUEUE_TESTING=1)
target_link_libraries(test_core_poll PRIVATE uim_core)
target_include_directories(test_core_poll PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
add_test(NAME core_poll COMMAND test_core_poll)

add_executable(test_core_runtime test_core_runtime.c)
target_link_libraries(test_core_runtime PRIVATE uim_core)
add_test(NAME core_runtime COMMAND test_core_runtime)

add_executable(test_core_provider_source test_provider_source.c)
target_link_libraries(test_core_provider_source PRIVATE uim_core)
add_test(NAME core_provider_source COMMAND test_core_provider_source)

add_library(test_core_runtime_abi_c_layout OBJECT test_core_runtime_abi.c)
target_link_libraries(test_core_runtime_abi_c_layout PRIVATE uim_core)
add_executable(test_core_runtime_abi_cpp test_core_runtime_abi.cpp
  $<TARGET_OBJECTS:test_core_runtime_abi_c_layout>)
target_link_libraries(test_core_runtime_abi_cpp PRIVATE uim_core)
add_test(NAME core_runtime_abi_cpp COMMAND test_core_runtime_abi_cpp)

add_executable(test_core_provider_registry test_provider_registry.c)
target_link_libraries(test_core_provider_registry PRIVATE uim_core)
add_test(NAME core_provider_registry COMMAND test_core_provider_registry)

add_executable(test_core_provider_registry_abi test_provider_registry_abi.c)
target_link_libraries(test_core_provider_registry_abi PRIVATE uim_core)
add_test(NAME core_provider_registry_abi COMMAND test_core_provider_registry_abi)

add_executable(test_core_capability_registry test_capability_registry.c)
target_link_libraries(test_core_capability_registry PRIVATE uim_core)
add_test(NAME core_capability_registry COMMAND test_core_capability_registry)

add_executable(test_core_task test_task.c)
target_link_libraries(test_core_task PRIVATE uim_core)
add_test(NAME core_task COMMAND test_core_task)

add_executable(test_core_task_abi_c test_task_abi.c)
target_link_libraries(test_core_task_abi_c PRIVATE uim_core)
add_test(NAME core_task_abi_c COMMAND test_core_task_abi_c)
configure_file(test_task_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_task_abi_cpp.cpp COPYONLY)
add_executable(test_core_task_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_task_abi_cpp.cpp)
target_link_libraries(test_core_task_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_task_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_task_abi_cpp COMMAND test_core_task_abi_cpp)

add_executable(test_core_capability_abi test_capability_abi.c)
target_link_libraries(test_core_capability_abi PRIVATE uim_core)
add_test(NAME core_capability_abi COMMAND test_core_capability_abi)

# Recompile the same public ABI assertions as C++ without adding a parallel
# source path to the approved implementation set.
configure_file(test_capability_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_capability_abi_cpp.cpp COPYONLY)
add_executable(test_core_capability_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_capability_abi_cpp.cpp)
target_link_libraries(test_core_capability_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_capability_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_capability_abi_cpp COMMAND test_core_capability_abi_cpp)

add_executable(test_core_messaging test_messaging.c)
target_link_libraries(test_core_messaging PRIVATE uim_core)
add_test(NAME core_messaging COMMAND test_core_messaging)

add_executable(test_core_identity test_identity.c)
target_include_directories(test_core_identity PRIVATE
  ${PROJECT_SOURCE_DIR}/core/runtime
  ${PROJECT_SOURCE_DIR}/core/capability)
target_link_libraries(test_core_identity PRIVATE uim_core)
add_test(NAME core_identity COMMAND test_core_identity)

add_executable(test_core_crypto_backend test_crypto_backend.c)
target_include_directories(test_core_crypto_backend PRIVATE ${PROJECT_SOURCE_DIR}/core/runtime)
target_link_libraries(test_core_crypto_backend PRIVATE uim_core)
if(UIM_CRYPTO_BACKEND STREQUAL "MCU" AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
   CMAKE_C_COMPILER_ID STREQUAL "GNU")
  target_compile_definitions(test_core_crypto_backend PRIVATE UIM_TEST_CRYPTO_HEAP_GUARD=1)
  target_link_options(test_core_crypto_backend PRIVATE
    -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
endif()
add_test(NAME core_crypto_backend COMMAND test_core_crypto_backend)

add_executable(test_core_resource_abi_c test_resource_abi.c)
target_link_libraries(test_core_resource_abi_c PRIVATE uim_core)
add_test(NAME core_resource_abi_c COMMAND test_core_resource_abi_c)
configure_file(test_resource_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_resource_abi_cpp.cpp COPYONLY)
add_executable(test_core_resource_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_resource_abi_cpp.cpp)
target_link_libraries(test_core_resource_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_resource_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_resource_abi_cpp COMMAND test_core_resource_abi_cpp)

add_executable(test_core_messaging_abi_c test_messaging_abi.c)
target_link_libraries(test_core_messaging_abi_c PRIVATE uim_core)
add_test(NAME core_messaging_abi_c COMMAND test_core_messaging_abi_c)
configure_file(test_messaging_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_messaging_abi_cpp.cpp COPYONLY)
add_executable(test_core_messaging_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_messaging_abi_cpp.cpp)
target_link_libraries(test_core_messaging_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_messaging_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_messaging_abi_cpp COMMAND test_core_messaging_abi_cpp)

add_executable(test_core_identity_abi_c test_identity_abi.c)
target_link_libraries(test_core_identity_abi_c PRIVATE uim_core)
add_test(NAME core_identity_abi_c COMMAND test_core_identity_abi_c)
configure_file(test_identity_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_identity_abi_cpp.cpp COPYONLY)
add_executable(test_core_identity_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_identity_abi_cpp.cpp)
target_link_libraries(test_core_identity_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_identity_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_identity_abi_cpp COMMAND test_core_identity_abi_cpp)

add_executable(test_core_routing_abi_c test_routing_abi.c)
target_link_libraries(test_core_routing_abi_c PRIVATE uim_core)
add_test(NAME core_routing_abi_c COMMAND test_core_routing_abi_c)
configure_file(test_routing_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_routing_abi_cpp.cpp COPYONLY)
add_executable(test_core_routing_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_routing_abi_cpp.cpp)
target_link_libraries(test_core_routing_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_routing_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_routing_abi_cpp COMMAND test_core_routing_abi_cpp)

add_executable(test_core_remote_capability_abi_c
  test_remote_capability_abi.c)
target_link_libraries(test_core_remote_capability_abi_c PRIVATE uim_core)
add_test(NAME core_remote_capability_abi_c
  COMMAND test_core_remote_capability_abi_c)
configure_file(test_remote_capability_abi.c
  ${CMAKE_CURRENT_BINARY_DIR}/test_remote_capability_abi_cpp.cpp COPYONLY)
add_executable(test_core_remote_capability_abi_cpp
  ${CMAKE_CURRENT_BINARY_DIR}/test_remote_capability_abi_cpp.cpp)
target_link_libraries(test_core_remote_capability_abi_cpp PRIVATE uim_core)
target_compile_features(test_core_remote_capability_abi_cpp PRIVATE cxx_std_17)
add_test(NAME core_remote_capability_abi_cpp
  COMMAND test_core_remote_capability_abi_cpp)
