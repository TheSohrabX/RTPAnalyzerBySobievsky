# Core Network Library
add_library(core_network STATIC
    RtpPacket.h
    RtpPacket.cpp
    Pipeline.h
    GstRtpPayloaderEngine.h
    GstRtpPayloaderEngine.cpp
    VideoRtpPayloaderStage.h
    VideoRtpPayloaderStage.cpp
    AudioRtpPayloaderStage.h
    AudioRtpPayloaderStage.cpp
    UdpSenderStage.h
    UdpSenderStage.cpp
)

target_compile_features(core_network PUBLIC cxx_std_20)

target_include_directories(core_network PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../video
    ${CMAKE_CURRENT_SOURCE_DIR}/../audio
)

target_link_libraries(core_network PUBLIC
    Qt6::Core
    Qt6::Network
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
    ws2_32
)
