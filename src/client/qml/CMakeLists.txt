# Client QML Module
qt_add_library(client_qml STATIC)

qt_add_qml_module(client_qml
    URI "App.Client.Qml"
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/App/Client/Qml"
    QML_FILES
        Main.qml
        TelemetryChartsPanel.qml
        JitterBufferPanel.qml
)

target_compile_features(client_qml PUBLIC cxx_std_20)

target_link_libraries(client_qml PUBLIC
    Qt6::Core
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
    Qt6::Graphs
    app_ui
    client_gui
)
