add_executable(s3_mesh_tests test_mesh.cpp)
target_link_libraries(s3_mesh_tests PRIVATE s3_mesh)
add_test(NAME s3_mesh_contract COMMAND s3_mesh_tests ${CMAKE_CURRENT_SOURCE_DIR}/expected.txt)
set_tests_properties(s3_mesh_contract PROPERTIES TIMEOUT 10)
