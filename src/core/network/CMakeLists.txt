# Core Network Library
add_library(core_network INTERFACE)

target_compile_features(core_network INTERFACE cxx_std_20)

target_include_directories(core_network INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
