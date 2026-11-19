# Core Network C++20 Module Library
add_library(core_network)

target_compile_features(core_network PUBLIC cxx_std_20)

target_sources(core_network

    PUBLIC
        FILE_SET CXX_MODULES FILES
            Pipeline.cppm
)

target_include_directories(core_network PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

