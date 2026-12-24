add_executable(test_simulation_clock_timer_hal test_simulation_clock_timer_hal.cpp)
target_link_libraries(test_simulation_clock_timer_hal PRIVATE uim_simulation_clock_timer_hal)
target_compile_features(test_simulation_clock_timer_hal PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_clock_timer_hal PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_clock_timer_hal COMMAND test_simulation_clock_timer_hal)

add_executable(test_simulation_runtime_host test_simulation_runtime_host.cpp)
target_link_libraries(test_simulation_runtime_host PRIVATE
  uim_simulation_runtime_host)
target_compile_features(test_simulation_runtime_host PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_runtime_host PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_runtime_host COMMAND test_simulation_runtime_host)

add_executable(test_simulation_runtime_session
  test_simulation_runtime_session.cpp)
target_link_libraries(test_simulation_runtime_session PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_runtime_session PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_runtime_session PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_runtime_session COMMAND test_simulation_runtime_session)

add_executable(test_simulation_identity_discovery
  test_simulation_identity_discovery.cpp)
target_link_libraries(test_simulation_identity_discovery PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_identity_discovery PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_identity_discovery PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_identity_discovery
  COMMAND test_simulation_identity_discovery)

add_executable(test_simulation_multihop test_simulation_multihop.cpp)
target_link_libraries(test_simulation_multihop PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_multihop PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_multihop PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_multihop COMMAND test_simulation_multihop)

add_executable(test_simulation_remote_capability
  test_simulation_remote_capability.cpp)
target_link_libraries(test_simulation_remote_capability PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_remote_capability PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_remote_capability PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_remote_capability
  COMMAND test_simulation_remote_capability)

add_executable(test_simulation_distributed_resources
  test_simulation_distributed_resources.cpp)
target_link_libraries(test_simulation_distributed_resources PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_distributed_resources PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_distributed_resources PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_distributed_resources
  COMMAND test_simulation_distributed_resources)

add_executable(test_simulation_runtime_lifecycle
  test_simulation_runtime_lifecycle.cpp)
target_link_libraries(test_simulation_runtime_lifecycle PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_runtime_lifecycle PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_runtime_lifecycle PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_runtime_lifecycle
  COMMAND test_simulation_runtime_lifecycle)

add_executable(test_simulation_runtime_scale
  test_simulation_runtime_scale.cpp)
target_link_libraries(test_simulation_runtime_scale PRIVATE
  uim_simulation_runtime_session)
target_compile_features(test_simulation_runtime_scale PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_runtime_scale PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_runtime_scale COMMAND test_simulation_runtime_scale)

add_executable(test_simulation_provider_routes
  test_simulation_provider_routes.cpp
  ${PROJECT_SOURCE_DIR}/platforms/simulation/provider_route_table.cpp)
target_include_directories(test_simulation_provider_routes PRIVATE
  ${PROJECT_SOURCE_DIR}/platforms/simulation)
target_link_libraries(test_simulation_provider_routes PRIVATE
  uim_simulation_runtime_host)
target_compile_features(test_simulation_provider_routes PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_simulation_provider_routes PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulation_provider_routes COMMAND test_simulation_provider_routes)

add_executable(test_zephyr_udp_endpoint
  zephyr/test_udp_endpoint.c
  ${PROJECT_SOURCE_DIR}/platforms/zephyr/src/udp_endpoint.c)
target_include_directories(test_zephyr_udp_endpoint PRIVATE
  ${PROJECT_SOURCE_DIR}/platforms/zephyr/include)
target_compile_features(test_zephyr_udp_endpoint PRIVATE c_std_11)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_zephyr_udp_endpoint PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME zephyr_udp_endpoint COMMAND test_zephyr_udp_endpoint)
