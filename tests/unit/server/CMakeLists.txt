# Server Unit Tests
add_executable(unit_test_video_capture test_video_capture.cpp)
target_link_libraries(unit_test_video_capture PRIVATE core_server_video Qt6::Core)
add_test(NAME unit_test_video_capture COMMAND unit_test_video_capture)

add_executable(unit_test_audio_capture test_audio_capture.cpp)
target_link_libraries(unit_test_audio_capture PRIVATE core_server_audio Qt6::Core)
add_test(NAME unit_test_audio_capture COMMAND unit_test_audio_capture)

add_executable(unit_test_file_video_device test_file_video_device.cpp)
target_compile_definitions(unit_test_file_video_device PRIVATE
    TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../fixtures"
)
target_link_libraries(unit_test_file_video_device PRIVATE core_server_video Qt6::Core)
add_test(NAME unit_test_file_video_device COMMAND unit_test_file_video_device)

add_executable(unit_test_file_audio_device test_file_audio_device.cpp)
target_compile_definitions(unit_test_file_audio_device PRIVATE
    TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../fixtures"
)
target_link_libraries(unit_test_file_audio_device PRIVATE core_server_audio Qt6::Core)
add_test(NAME unit_test_file_audio_device COMMAND unit_test_file_audio_device)

add_executable(unit_test_server_controller test_server_controller.cpp)
target_compile_definitions(unit_test_server_controller PRIVATE
    TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../fixtures"
)
target_link_libraries(unit_test_server_controller PRIVATE
    server_gui
    server_core
    Qt6::Core
    Qt6::Quick
)
add_test(NAME unit_test_server_controller COMMAND unit_test_server_controller)
