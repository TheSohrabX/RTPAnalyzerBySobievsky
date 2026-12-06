# Client GUI Bridge Module
qt_add_library(client_gui STATIC
    StreamingClientController.h
    StreamingClientController.cpp
)

target_compile_features(client_gui PUBLIC cxx_std_20)

target_include_directories(client_gui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(client_gui PUBLIC
    Qt6::Core
    Qt6::Quick
    Qt6::Qml
    Qt6::Multimedia
    client_core
)

qt_add_qml_module(client_gui
    URI "App.Client.Gui"
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/App/Client/Gui"
)
