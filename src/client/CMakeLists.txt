# Client Application Core Library
add_library(client_core STATIC
    ClientConfig.h
    ClientDaemon.h
    ClientDaemon.cpp
)

target_compile_features(client_core PUBLIC cxx_std_20)

target_include_directories(client_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(client_core PUBLIC
    core_shared_utils
    core_shared_network
    core_shared_video
    core_shared_audio
    core_client_network
    core_client_video
    core_client_audio
    Qt6::Core
    Qt6::Multimedia
    Qt6::Network
)

add_subdirectory(gui)
add_subdirectory(qml)

# Client Application Executable
set(CLIENT_APP_SOURCES main.cpp)

if(WIN32)
    list(APPEND CLIENT_APP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/assets/client_icon.rc")
endif()

qt_add_executable(rtp_streamer_client
    ${CLIENT_APP_SOURCES}
)

qt_add_resources(rtp_streamer_client "client_app_icons"
    PREFIX "/app/client"
    FILES
        assets/client_icon.png
)

target_compile_features(rtp_streamer_client PUBLIC cxx_std_20)

target_link_libraries(rtp_streamer_client PRIVATE
    client_core
    client_gui
    client_qml
    app_ui
    app_uiplugin
    app_uiplugin_init
    client_qmlplugin
    client_guiplugin
    client_qmlplugin_init
    client_guiplugin_init
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::QuickControls2
    Qt6::Multimedia
    Qt6::Graphs
)
