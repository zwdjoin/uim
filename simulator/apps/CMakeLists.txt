add_library(uim_simulation_scenario_config scenario_config.cpp)
target_include_directories(uim_simulation_scenario_config PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/third_party)
target_link_libraries(uim_simulation_scenario_config PUBLIC
  uim_simulation_runtime_session)
target_compile_features(uim_simulation_scenario_config PUBLIC cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(uim_simulation_scenario_config PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(temperature_sampling_demo temperature_sampling_demo.cpp)
target_link_libraries(temperature_sampling_demo PRIVATE
  uim_simulation_runtime_session)
target_compile_features(temperature_sampling_demo PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(temperature_sampling_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME temperature_sampling_demo_smoke
  COMMAND temperature_sampling_demo --devices 1 --duration-ns 20 --period-ns 10)
add_test(NAME temperature_sampling_demo_rejects_invalid_devices
  COMMAND temperature_sampling_demo --devices 0)
set_tests_properties(temperature_sampling_demo_rejects_invalid_devices
  PROPERTIES WILL_FAIL TRUE)

add_executable(two_core_message_demo two_core_message_demo.cpp)
target_link_libraries(two_core_message_demo PRIVATE
  uim_simulation_runtime_session)
target_compile_features(two_core_message_demo PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(two_core_message_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME two_core_message_demo_smoke COMMAND two_core_message_demo)

add_executable(two_core_identity_demo two_core_identity_demo.cpp)
target_link_libraries(two_core_identity_demo PRIVATE
  uim_simulation_runtime_session)
target_compile_features(two_core_identity_demo PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(two_core_identity_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME two_core_identity_demo_smoke COMMAND two_core_identity_demo)

add_executable(two_core_remote_capability_demo
  two_core_remote_capability_demo.cpp)
target_link_libraries(two_core_remote_capability_demo PRIVATE
  uim_simulation_runtime_session)
target_compile_features(two_core_remote_capability_demo PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(two_core_remote_capability_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME two_core_remote_capability_demo_smoke
  COMMAND two_core_remote_capability_demo)

add_executable(network_scale_demo network_scale_demo.cpp)
target_link_libraries(network_scale_demo PRIVATE
  uim_simulation_runtime_session)
target_compile_features(network_scale_demo PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(network_scale_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME network_scale_demo_smoke COMMAND network_scale_demo 2)
set_tests_properties(network_scale_demo_smoke PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\\\"remote_query_id\\\".*\\\"remote_invoke_id\\\".*\\\"completions_consumed\\\".*\\\"frames_pending_peak\\\".*\\\"frame_bytes_pending_peak\\\".*\\\"network_packet_capacity\\\".*\\\"core_allocator_peak_sum_bytes\\\".*\\\"process_peak_rss_bytes\\\".*\\\"wall_ns\\\"")
add_test(NAME network_scale_demo_configurable_topology
  COMMAND network_scale_demo --devices 5 --topology grid --grid-columns 3)
add_test(NAME network_scale_demo_rejects_unsupported_size
  COMMAND network_scale_demo --devices 101)
set_tests_properties(network_scale_demo_rejects_unsupported_size
  PROPERTIES WILL_FAIL TRUE)
add_test(NAME network_scale_demo_rejects_invalid_explicit_link
  COMMAND network_scale_demo --devices 2 --topology explicit --link 1:1)
set_tests_properties(network_scale_demo_rejects_invalid_explicit_link
  PROPERTIES WILL_FAIL TRUE)

add_library(uim_collaboration STATIC distributed_collaboration_demo.cpp)
target_link_libraries(uim_collaboration PUBLIC uim_simulation_scenario_config)
add_executable(distributed_collaboration_demo demo_main.cpp)
add_executable(uim_worker worker.cpp)
target_link_libraries(uim_worker PRIVATE uim_collaboration)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(uim_collaboration PRIVATE -Wall -Wextra -Wpedantic -Werror)
  target_compile_options(uim_worker PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
target_link_libraries(distributed_collaboration_demo PRIVATE uim_collaboration)
target_compile_features(distributed_collaboration_demo PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(distributed_collaboration_demo PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME distributed_collaboration_demo_smoke
  COMMAND distributed_collaboration_demo --devices 3 --tasks 2 --topology chain)
set_tests_properties(distributed_collaboration_demo_smoke PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"cores_closed\":3.*\"tasks_succeeded\":2.*\"virtual_energy_rx_uj\":[1-9][0-9]*.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_heterogeneous_environment
  COMMAND distributed_collaboration_demo --scenario
    ${PROJECT_SOURCE_DIR}/scenarios/runtime/four-device-heterogeneous-environment.json)
set_tests_properties(distributed_collaboration_demo_heterogeneous_environment
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"tasks_succeeded\":3.*\"temperature_samples_aggregated\":1.*\"humidity_samples_aggregated\":1.*\"pressure_samples_aggregated\":1.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_4_core_chain_discovery
  COMMAND distributed_collaboration_demo --devices 4 --tasks 0 --topology chain)
set_tests_properties(distributed_collaboration_demo_4_core_chain_discovery
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"cores_created\":4.*\"cores_closed\":4.*\"frames_delivered\":[1-9][0-9]*.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_100_core_chain_multihop
  COMMAND distributed_collaboration_demo --devices 100 --tasks 1
    --topology chain --executor 99)
set_tests_properties(distributed_collaboration_demo_100_core_chain_multihop
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"configured_cores\":100.*\"cores_created\":100.*\"cores_closed\":100.*\"topology\":\"chain\".*\"tasks_succeeded\":1.*\"frames_dropped\":0.*\"frames_pending\":0.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_100_core_ring_multihop
  COMMAND distributed_collaboration_demo --devices 100 --tasks 1
    --topology ring --executor 50)
set_tests_properties(distributed_collaboration_demo_100_core_ring_multihop
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"configured_cores\":100.*\"cores_created\":100.*\"cores_closed\":100.*\"topology\":\"ring\".*\"tasks_succeeded\":1.*\"frames_dropped\":0.*\"frames_pending\":0.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_100_core_grid_multihop
  COMMAND distributed_collaboration_demo --devices 100 --tasks 1
    --topology grid --executor 99)
set_tests_properties(distributed_collaboration_demo_100_core_grid_multihop
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"configured_cores\":100.*\"cores_created\":100.*\"cores_closed\":100.*\"topology\":\"grid\".*\"tasks_succeeded\":1.*\"frames_dropped\":0.*\"frames_pending\":0.*\"close\":\"ok\"")
set(_uim_explicit_chain_link_args)
foreach(_device_index RANGE 1 99)
  math(EXPR _previous_device_index "${_device_index} - 1")
  list(APPEND _uim_explicit_chain_link_args
    --link "${_previous_device_index}:${_device_index}")
endforeach()
add_test(NAME distributed_collaboration_demo_100_core_explicit_sparse_multihop
  COMMAND distributed_collaboration_demo --devices 100 --tasks 1
    --topology explicit --executor 99 ${_uim_explicit_chain_link_args})
set_tests_properties(distributed_collaboration_demo_100_core_explicit_sparse_multihop
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"configured_cores\":100.*\"cores_created\":100.*\"cores_closed\":100.*\"topology\":\"explicit\".*\"tasks_succeeded\":1.*\"frames_dropped\":0.*\"frames_pending\":0.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_scenario
  COMMAND distributed_collaboration_demo --scenario
    ${PROJECT_SOURCE_DIR}/scenarios/runtime/three-device-chain.json)
set_tests_properties(distributed_collaboration_demo_scenario PROPERTIES
  PASS_REGULAR_EXPRESSION
    "\"scenario_id\":\"three-device-chain-temperature-v1\".*\"cores_created\":3.*\"tasks_succeeded\":1.*\"resources\":.*\"des_owned_storage_bytes\":.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_hundred_core_chain_baseline
  COMMAND distributed_collaboration_demo --scenario
    ${PROJECT_SOURCE_DIR}/scenarios/runtime/one-hundred-chain-baseline.json)
set_tests_properties(distributed_collaboration_demo_hundred_core_chain_baseline
  PROPERTIES PASS_REGULAR_EXPRESSION
    "\"configured_cores\":100.*\"cores_created\":100.*\"cores_closed\":100.*\"topology\":\"chain\".*\"frames_delivered\":[1-9][0-9]*.*\"frames_dropped\":0.*\"close\":\"ok\"")
add_test(NAME distributed_collaboration_demo_rejects_unknown_scenario_version
  COMMAND distributed_collaboration_demo --scenario
    ${PROJECT_SOURCE_DIR}/scenarios/runtime/invalid-version.json)
set_tests_properties(distributed_collaboration_demo_rejects_unknown_scenario_version
  PROPERTIES WILL_FAIL TRUE)
add_test(NAME distributed_collaboration_demo_rejects_task_over_capacity
  COMMAND distributed_collaboration_demo --devices 2 --tasks 2)
set_tests_properties(distributed_collaboration_demo_rejects_task_over_capacity
  PROPERTIES WILL_FAIL TRUE)
