# Shared Audio Library
add_library(core_shared_audio INTERFACE
    RawAudioFrame.h
    EncodedAudioPacket.h
)

target_compile_features(core_shared_audio INTERFACE cxx_std_20)

target_include_directories(core_shared_audio INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_shared_audio INTERFACE
    Qt6::Core
)
