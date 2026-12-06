# Server QML Module
qt_add_library(server_qml STATIC)

qt_add_qml_module(server_qml
    URI "App.Server.Qml"
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/App/Server/Qml"
    QML_FILES
        Main.qml
        VideoControlCard.qml
        AudioControlCard.qml
        ServerTelemetryPanel.qml
)

target_compile_features(server_qml PUBLIC cxx_std_20)

target_link_libraries(server_qml PUBLIC
    Qt6::Core
    Qt6::Quick
    Qt6::QuickControls2
    app_ui
    server_gui
)
