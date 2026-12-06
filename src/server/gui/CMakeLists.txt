# Server GUI Bridge Module
qt_add_library(server_gui STATIC
    StreamingServerController.h
    StreamingServerController.cpp
)

target_compile_features(server_gui PUBLIC cxx_std_20)

target_compile_definitions(server_gui PRIVATE
    DEFAULT_PROJECT_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures"
)

target_include_directories(server_gui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(server_gui PUBLIC
    Qt6::Core
    Qt6::Quick
    Qt6::Qml
    server_core
)

qt_add_qml_module(server_gui
    URI "App.Server.Gui"
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/App/Server/Gui"
)
