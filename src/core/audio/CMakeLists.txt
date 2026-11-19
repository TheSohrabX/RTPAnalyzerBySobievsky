# Core Audio C++20 Module Library
add_library(core_audio)

target_compile_features(core_audio PUBLIC cxx_std_20)

target_include_directories(core_audio PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_audio PUBLIC
    core_network
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
)
