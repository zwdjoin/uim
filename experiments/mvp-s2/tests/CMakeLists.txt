add_executable(s2_mesh_tests test_mesh.cpp)
target_link_libraries(s2_mesh_tests PRIVATE s2_mesh)
add_test(NAME s2_mesh_contract COMMAND s2_mesh_tests ${CMAKE_CURRENT_SOURCE_DIR}/expected.txt)
set_tests_properties(s2_mesh_contract PROPERTIES TIMEOUT 10)
