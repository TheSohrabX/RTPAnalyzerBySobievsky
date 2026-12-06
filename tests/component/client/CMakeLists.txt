# Client Component Tests
add_executable(component_test_video_decoders test_video_decoders.cpp)
target_link_libraries(component_test_video_decoders PRIVATE
    core_server_video
    core_server_network
    core_client_video
)
add_test(NAME component_test_video_decoders COMMAND component_test_video_decoders)

add_executable(component_test_audio_decoders test_audio_decoders.cpp)
target_link_libraries(component_test_audio_decoders PRIVATE
    core_server_audio
    core_server_network
    core_client_audio
)
add_test(NAME component_test_audio_decoders COMMAND component_test_audio_decoders)
