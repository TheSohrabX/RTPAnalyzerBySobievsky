# Server Application Core Library
add_library(server_core STATIC
    StreamerConfig.h
    StreamerDaemon.h
    StreamerDaemon.cpp
)

target_compile_features(server_core PUBLIC cxx_std_20)

target_include_directories(server_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(server_core PUBLIC
    core_shared_utils
    core_shared_network
    core_shared_video
    core_shared_audio
    core_server_video
    core_server_audio
    core_server_network
    Qt6::Core
    Qt6::Network
)

add_subdirectory(gui)
