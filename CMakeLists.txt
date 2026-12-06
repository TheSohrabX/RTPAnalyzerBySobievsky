cmake_minimum_required(VERSION 3.26)

project(RTPAnalyzerBySobievsky LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Project uses standard headers/sources; disable module scanning so MinGW Makefiles and Ninja both work
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Quick QuickControls2 Multimedia Network Graphs)
qt_standard_project_setup(REQUIRES 6.12)

# Set QML import path for Qt Creator code model and tooling
list(APPEND QML_IMPORT_PATH
    "${CMAKE_BINARY_DIR}/qml"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set(QML_IMPORT_PATH "${QML_IMPORT_PATH}" CACHE STRING "Qt Creator QML import paths" FORCE)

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
pkg_check_modules(GST_VIDEO REQUIRED IMPORTED_TARGET gstreamer-video-1.0)

add_subdirectory(src)

enable_testing()
add_subdirectory(tests)

