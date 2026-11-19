# Server Network Library
add_library(core_server_network STATIC
    GstRtpPayloaderEngine.h
    GstRtpPayloaderEngine.cpp
    VideoRtpPayloaderStage.h
    VideoRtpPayloaderStage.cpp
    AudioRtpPayloaderStage.h
    AudioRtpPayloaderStage.cpp
    UdpSenderStage.h
    UdpSenderStage.cpp
    RtcpSenderSession.h
    RtcpSenderSession.cpp
)

target_compile_features(core_server_network PUBLIC cxx_std_20)

target_include_directories(core_server_network PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_server_network PUBLIC
    core_shared_utils
    core_shared_network
    core_shared_video
    core_shared_audio
    Qt6::Core
    Qt6::Network
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
    ws2_32
)
