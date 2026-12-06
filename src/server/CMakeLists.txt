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
add_subdirectory(qml)

# Server Application Executable
add_executable(rtp_streamer_server
    main.cpp
)

target_compile_features(rtp_streamer_server PUBLIC cxx_std_20)

target_link_libraries(rtp_streamer_server PRIVATE
    server_core
    server_gui
    server_qml
    app_ui
    app_uiplugin
    app_uiplugin_init
    server_qmlplugin
    server_guiplugin
    server_qmlplugin_init
    server_guiplugin_init
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::QuickControls2
)
