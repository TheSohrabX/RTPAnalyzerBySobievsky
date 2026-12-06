# Server Video Library
add_library(core_server_video STATIC
    CameraIODevice.h
    CameraIODevice.cpp
    FileVideoDevice.h
    FileVideoDevice.cpp
    VideoFrameCaptureStage.h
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

target_compile_features(core_server_video PUBLIC cxx_std_20)

target_include_directories(core_server_video PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_server_video PUBLIC
    core_shared_utils
    core_shared_video
    Qt6::Core
    Qt6::Multimedia
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_VIDEO
)
