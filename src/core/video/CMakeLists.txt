# Core Video C++20 Module Library
add_library(core_video)

target_compile_features(core_video PUBLIC cxx_std_20)

target_include_directories(core_video PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(core_video PUBLIC
    core_network
    PkgConfig::GST
    PkgConfig::GST_APP
    PkgConfig::GST_RTP
)
