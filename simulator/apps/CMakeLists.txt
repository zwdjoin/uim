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
