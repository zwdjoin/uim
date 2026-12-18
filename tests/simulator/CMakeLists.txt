add_executable(test_virtual_clock test_virtual_clock.cpp)
target_link_libraries(test_virtual_clock PRIVATE uim_sim_kernel)
target_compile_features(test_virtual_clock PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_virtual_clock PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulator_virtual_clock COMMAND test_virtual_clock)

add_executable(test_indexed_event_heap test_indexed_event_heap.cpp)
target_link_libraries(test_indexed_event_heap PRIVATE uim_sim_kernel)
target_compile_features(test_indexed_event_heap PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_indexed_event_heap PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulator_indexed_event_heap COMMAND test_indexed_event_heap)

add_executable(test_event_scheduler test_event_scheduler.cpp)
target_link_libraries(test_event_scheduler PRIVATE uim_sim_kernel)
target_compile_features(test_event_scheduler PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_event_scheduler PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulator_event_scheduler COMMAND test_event_scheduler)

add_executable(test_des_loop test_des_loop.cpp)
target_link_libraries(test_des_loop PRIVATE uim_sim_kernel)
target_compile_features(test_des_loop PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_des_loop PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulator_des_loop COMMAND test_des_loop)

add_executable(test_scenario_config test_scenario_config.cpp)
target_link_libraries(test_scenario_config PRIVATE
  uim_simulation_scenario_config)
target_compile_features(test_scenario_config PRIVATE cxx_std_17)
target_compile_definitions(test_scenario_config PRIVATE
  UIM_TEST_SCENARIO_PATH="${PROJECT_SOURCE_DIR}/scenarios/runtime/three-device-chain.json"
  UIM_TEST_HETEROGENEOUS_SCENARIO_PATH="${PROJECT_SOURCE_DIR}/scenarios/runtime/four-device-heterogeneous-environment.json")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(test_scenario_config PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME simulator_scenario_config COMMAND test_scenario_config)
