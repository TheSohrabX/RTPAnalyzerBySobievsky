# Server Audio Library
add_library(core_server_audio STATIC
    MicrophoneIODevice.h
    MicrophoneIODevice.cpp
    FileAudioDevice.h
    FileAudioDevice.cpp
    AudioFrameCaptureStage.h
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

target_compile_features(core_server_audio PUBLIC cxx_std_20)

target_include_directories(core_server_audio PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_server_audio PUBLIC
    core_shared_utils
    core_shared_audio
    Qt6::Core
    Qt6::Multimedia
    PkgConfig::GST
    PkgConfig::GST_APP
)
