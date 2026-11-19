# Shared Core Utils
add_library(core_shared_utils INTERFACE
    Pipeline.h
)

target_compile_features(core_shared_utils INTERFACE cxx_std_20)

target_include_directories(core_shared_utils INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
