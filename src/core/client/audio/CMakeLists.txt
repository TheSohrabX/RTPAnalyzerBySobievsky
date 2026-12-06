# Client Audio Decoder & Playback Library
add_library(core_client_audio STATIC
    IAudioDecoderStage.h
    GstAudioDecoderEngine.h
    GstAudioDecoderEngine.cpp
    OpusDecoderStage.h
    OpusDecoderStage.cpp
    PcmuDecoderStage.h
    PcmuDecoderStage.cpp
    DynamicAudioDecoderStage.h
    DynamicAudioDecoderStage.cpp
    AudioOutputPlayer.h
    AudioOutputPlayer.cpp
)

target_compile_features(core_client_audio PUBLIC cxx_std_20)

target_include_directories(core_client_audio PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_client_audio PUBLIC
    core_shared_utils
    core_shared_network
    core_shared_audio
    Qt6::Core
    Qt6::Multimedia
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
)
