# Shared Video Library
add_library(core_shared_video INTERFACE
    RawVideoFrame.h
    EncodedVideoPacket.h
)

target_compile_features(core_shared_video INTERFACE cxx_std_20)

target_include_directories(core_shared_video INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_shared_video INTERFACE
    Qt6::Core
)
