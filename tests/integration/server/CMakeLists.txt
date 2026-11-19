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
