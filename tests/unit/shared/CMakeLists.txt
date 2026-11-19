# Shared Unit Tests
add_executable(unit_test_pipeline test_pipeline.cpp)
target_link_libraries(unit_test_pipeline PRIVATE core_shared_utils)
add_test(NAME unit_test_pipeline COMMAND unit_test_pipeline)
