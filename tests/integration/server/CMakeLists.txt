# Server Integration Tests
add_executable(integration_test_video_pipeline test_video_pipeline.cpp)
target_link_libraries(integration_test_video_pipeline PRIVATE
    core_server_video
    core_server_network
    core_shared_network
    core_shared_utils
    Qt6::Core
    Qt6::Network
)
add_test(NAME integration_test_video_pipeline COMMAND integration_test_video_pipeline)

add_executable(integration_test_audio_pipeline test_audio_pipeline.cpp)
target_link_libraries(integration_test_audio_pipeline PRIVATE
    core_server_audio
    core_server_network
    core_shared_network
    core_shared_utils
    Qt6::Core
    Qt6::Network
)
add_test(NAME integration_test_audio_pipeline COMMAND integration_test_audio_pipeline)

add_executable(integration_test_rtcp test_rtcp_integration.cpp)
target_link_libraries(integration_test_rtcp PRIVATE
    core_server_network
    core_client_network
    core_shared_network
    core_shared_utils
    Qt6::Core
    Qt6::Network
)
add_test(NAME integration_test_rtcp COMMAND integration_test_rtcp)

add_executable(integration_test_streamer_daemon test_streamer_daemon.cpp)
target_compile_definitions(integration_test_streamer_daemon PRIVATE
    TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../fixtures"
)
target_link_libraries(integration_test_streamer_daemon PRIVATE
    server_core
    Qt6::Core
    Qt6::Network
)
add_test(NAME integration_test_streamer_daemon COMMAND integration_test_streamer_daemon)
