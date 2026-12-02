add_executable(s4_partial_tests test_engine.cpp)
target_link_libraries(s4_partial_tests PRIVATE s4_engine)
add_test(NAME s4_partial_contract COMMAND s4_partial_tests)
set_tests_properties(s4_partial_contract PROPERTIES TIMEOUT 15)
add_executable(s4_energy_tests test_energy.cpp)
target_link_libraries(s4_energy_tests PRIVATE s4_engine)
add_test(NAME s4_energy_accounting COMMAND s4_energy_tests)
set_tests_properties(s4_energy_accounting PROPERTIES TIMEOUT 15)
add_executable(s4_energy_routing_tests test_energy_routing.cpp)
target_link_libraries(s4_energy_routing_tests PRIVATE s4_engine s4_energy_router)
add_test(NAME s4_energy_routing COMMAND s4_energy_routing_tests)
set_tests_properties(s4_energy_routing PROPERTIES TIMEOUT 15)
add_executable(s4_distributed_routing_tests test_distributed_routing.cpp)
target_link_libraries(s4_distributed_routing_tests PRIVATE s4_engine s4_energy_router)
add_test(NAME s4_distributed_routing COMMAND s4_distributed_routing_tests)
set_tests_properties(s4_distributed_routing PROPERTIES TIMEOUT 120)
add_test(NAME s4_autonomous_routing_demo_replay COMMAND $<TARGET_FILE:uim-s4-autonomous-routing-demo>)
set_tests_properties(s4_autonomous_routing_demo_replay PROPERTIES TIMEOUT 60)
add_test(NAME s4_distributed_routing_strategy_comparison COMMAND $<TARGET_FILE:uim-s4-routing-strategy-comparison>)
set_tests_properties(s4_distributed_routing_strategy_comparison PROPERTIES TIMEOUT 180)
add_executable(s4_sleep_wake_tests test_sleep_wake.cpp)
target_link_libraries(s4_sleep_wake_tests PRIVATE s4_engine)
add_test(NAME s4_device_sleep_wake COMMAND s4_sleep_wake_tests)
set_tests_properties(s4_device_sleep_wake PROPERTIES TIMEOUT 15)
add_test(NAME s4_routing_lifetime_experiment COMMAND $<TARGET_FILE:uim-s4-routing-lifetime-experiment>)
set_tests_properties(s4_routing_lifetime_experiment PROPERTIES TIMEOUT 180)
add_test(NAME s4_energy_routing_demo_replay COMMAND $<TARGET_FILE:uim-s4-energy-routing-demo>)
add_test(NAME s4_energy_routing_100_demo_replay COMMAND $<TARGET_FILE:uim-s4-energy-routing-100-demo>)
set_tests_properties(s4_energy_routing_demo_replay s4_energy_routing_100_demo_replay PROPERTIES TIMEOUT 60)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/check_demo.cmake" [=[
file(READ "${EXPECTED}" expected_output)
execute_process(COMMAND "${DEMO}" RESULT_VARIABLE result OUTPUT_VARIABLE actual ERROR_VARIABLE diagnostics TIMEOUT 15)
if(NOT result EQUAL 0 OR NOT actual STREQUAL expected_output OR NOT diagnostics STREQUAL "")
 message(FATAL_ERROR "S4 partial demo mismatch: result=${result}; stdout=${actual}; stderr=${diagnostics}")
endif()
]=])
add_test(NAME s4_partial_demo_contract COMMAND ${CMAKE_COMMAND} -DDEMO=$<TARGET_FILE:uim-s4-partial-demo> -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/expected.txt -P ${CMAKE_CURRENT_BINARY_DIR}/check_demo.cmake)
set_tests_properties(s4_partial_demo_contract PROPERTIES TIMEOUT 15)
add_executable(s4_network_sleep_coordination_tests test_network_sleep_coordination.cpp)
target_link_libraries(s4_network_sleep_coordination_tests PRIVATE s4_engine)
add_test(NAME s4_network_sleep_coordination COMMAND s4_network_sleep_coordination_tests)
set_tests_properties(s4_network_sleep_coordination PROPERTIES TIMEOUT 60)

add_test(NAME s4_low_power_matrix COMMAND $<TARGET_FILE:uim-s4-low-power-matrix>)
set_tests_properties(s4_low_power_matrix PROPERTIES TIMEOUT 300)
add_test(NAME s4_low_power_matrix_rejects_zero
         COMMAND $<TARGET_FILE:uim-s4-low-power-matrix> --messages 0)
add_test(NAME s4_low_power_matrix_rejects_over_limit
         COMMAND $<TARGET_FILE:uim-s4-low-power-matrix> --messages 10001)
add_test(NAME s4_low_power_matrix_rejects_suffix
         COMMAND $<TARGET_FILE:uim-s4-low-power-matrix> --messages 250x)
add_test(NAME s4_low_power_matrix_rejects_overflow
         COMMAND $<TARGET_FILE:uim-s4-low-power-matrix> --messages 18446744073709551616)
set_tests_properties(
  s4_low_power_matrix_rejects_zero
  s4_low_power_matrix_rejects_over_limit
  s4_low_power_matrix_rejects_suffix
  s4_low_power_matrix_rejects_overflow
  PROPERTIES WILL_FAIL TRUE)

add_test(NAME s4_partition_recovery COMMAND $<TARGET_FILE:uim-s4-partition-recovery>)
set_tests_properties(s4_partition_recovery PROPERTIES TIMEOUT 60)

add_test(NAME s4_redundant_partition_recovery
         COMMAND $<TARGET_FILE:uim-s4-partition-recovery> --redundant)
set_tests_properties(s4_redundant_partition_recovery PROPERTIES TIMEOUT 60)
