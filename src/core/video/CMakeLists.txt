# Core Video Library
add_library(core_video STATIC
    CameraIODevice.h
    CameraIODevice.cpp
    RawVideoFrame.h
    VideoFrameCaptureStage.h
    EncodedVideoPacket.h
    IVideoEncoderStage.h
    GstEncoderEngine.h
    GstEncoderEngine.cpp
    H264EncoderStage.h
    H264EncoderStage.cpp
    VP8EncoderStage.h
    VP8EncoderStage.cpp
    DynamicVideoEncoderStage.h
    DynamicVideoEncoderStage.cpp
)

target_compile_features(core_video PUBLIC cxx_std_20)

target_include_directories(core_video PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../network
)

target_link_libraries(core_video PUBLIC
    core_network
    Qt6::Core
    Qt6::Multimedia
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
)
