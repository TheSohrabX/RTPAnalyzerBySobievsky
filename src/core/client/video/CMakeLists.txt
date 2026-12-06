# Client Video Decoder Library
add_library(core_client_video STATIC
    IVideoDecoderStage.h
    GstVideoDecoderEngine.h
    GstVideoDecoderEngine.cpp
    H264DecoderStage.h
    H264DecoderStage.cpp
    Vp8DecoderStage.h
    Vp8DecoderStage.cpp
    DynamicVideoDecoderStage.h
    DynamicVideoDecoderStage.cpp
)

target_compile_features(core_client_video PUBLIC cxx_std_20)

target_include_directories(core_client_video PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_client_video PUBLIC
    core_shared_utils
    core_shared_network
    core_shared_video
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
    PkgConfig::GST_VIDEO
)
