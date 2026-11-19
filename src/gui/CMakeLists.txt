# GUI Bridge Module (bridges C++20 core modules with Qt6 QML)
qt_add_library(gui_bridge STATIC)

target_compile_features(gui_bridge PUBLIC cxx_std_20)

target_link_libraries(gui_bridge PUBLIC
    Qt6::Core
    Qt6::Quick
    core_network
    core_video
    core_audio
)
