add_library(uim_simulation_clock_timer_hal STATIC clock_timer_hal.cpp)
target_include_directories(uim_simulation_clock_timer_hal PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/simulator/kernel)
target_link_libraries(uim_simulation_clock_timer_hal PUBLIC uim_sim_kernel)
target_compile_features(uim_simulation_clock_timer_hal PUBLIC cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(uim_simulation_clock_timer_hal PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_library(uim_simulation_runtime_host STATIC
  runtime_host.cpp
  virtual_temperature_provider.cpp)
target_include_directories(uim_simulation_runtime_host
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(uim_simulation_runtime_host
  PUBLIC uim_simulation_clock_timer_hal uim_core)
target_compile_features(uim_simulation_runtime_host PUBLIC cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(uim_simulation_runtime_host PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()

add_library(uim_simulation_runtime_session STATIC
  runtime_session.cpp virtual_network.cpp)
target_include_directories(uim_simulation_runtime_session
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(uim_simulation_runtime_session
  PUBLIC uim_simulation_runtime_host uim_sim_kernel)
target_compile_features(uim_simulation_runtime_session PUBLIC cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(uim_simulation_runtime_session PRIVATE
    -Wall -Wextra -Wpedantic -Werror)
endif()

# CORE-008: the fixed Host route table is compiled into the Runtime Host.
target_sources(uim_simulation_runtime_host PRIVATE provider_route_table.cpp)
