cmake_minimum_required(VERSION 3.26)

project(RTPAnalyzerBySobievsky LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.28")
    set(CMAKE_CXX_SCAN_FOR_MODULES ON)
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Quick QuickControls2 Multimedia Network)
qt_standard_project_setup(REQUIRES 6.12)

# Ensure uniform C++ module compiler flags across all targets
add_compile_options(-pthread -mms-bitfields)


# Prioritize GStreamer's native Windows pkg-config over MSYS2 cygwin pkg-config
if(EXISTS "C:/Program Files/gstreamer/1.0/mingw_x86_64/bin/pkg-config.exe")
    set(PKG_CONFIG_EXECUTABLE "C:/Program Files/gstreamer/1.0/mingw_x86_64/bin/pkg-config.exe" CACHE FILEPATH "pkg-config executable" FORCE)
endif()

find_package(PkgConfig REQUIRED)
set(ENV{PKG_CONFIG_PATH} "C:/Program Files/gstreamer/1.0/mingw_x86_64/lib/pkgconfig;$ENV{PKG_CONFIG_PATH}")


pkg_check_modules(GST REQUIRED IMPORTED_TARGET gstreamer-1.0)
pkg_check_modules(GST_APP REQUIRED IMPORTED_TARGET gstreamer-app-1.0)
pkg_check_modules(GST_RTP REQUIRED IMPORTED_TARGET gstreamer-rtp-1.0)

add_subdirectory(src)

enable_testing()
add_subdirectory(tests)

