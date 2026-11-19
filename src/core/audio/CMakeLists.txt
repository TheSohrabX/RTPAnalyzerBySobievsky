# Core Audio Library
add_library(core_audio STATIC
    MicrophoneIODevice.h
    MicrophoneIODevice.cpp
    RawAudioFrame.h
    AudioFrameCaptureStage.h
    EncodedAudioPacket.h
    IAudioEncoderStage.h
    GstAudioEncoderEngine.h
    GstAudioEncoderEngine.cpp
    OpusEncoderStage.h
    OpusEncoderStage.cpp
    PcmuEncoderStage.h
    PcmuEncoderStage.cpp
    DynamicAudioEncoderStage.h
    DynamicAudioEncoderStage.cpp
)

target_compile_features(core_audio PUBLIC cxx_std_20)

target_include_directories(core_audio PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../network
)

target_link_libraries(core_audio PUBLIC
    core_network
    Qt6::Core
    Qt6::Multimedia
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
)
