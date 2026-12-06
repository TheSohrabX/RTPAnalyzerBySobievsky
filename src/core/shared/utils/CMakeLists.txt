# Shared Core Utils
add_library(core_shared_utils STATIC
    Pipeline.h
    ProcessCpuMonitor.h
    ProcessCpuMonitor.cpp
    CsvMetricsLogger.h
    CsvMetricsLogger.cpp
)

target_compile_features(core_shared_utils PUBLIC cxx_std_20)

target_include_directories(core_shared_utils PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
