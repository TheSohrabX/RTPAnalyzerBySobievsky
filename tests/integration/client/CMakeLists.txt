# Client Integration Tests
add_executable(integration_test_e2e_server_client test_e2e_server_client.cpp)
target_compile_definitions(integration_test_e2e_server_client PRIVATE
    TEST_FIXTURE_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures"
)
target_link_libraries(integration_test_e2e_server_client PRIVATE
    server_core
    client_core
    Qt6::Core
)
add_test(NAME integration_test_e2e_server_client COMMAND integration_test_e2e_server_client)
