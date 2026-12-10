# Shared Dark Broadcast Studio QML Design System
qt_add_library(app_ui STATIC)

set_source_files_properties(StudioTheme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(app_ui
    URI "App.Ui"
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/App/Ui"
    QML_FILES
        StudioTheme.qml
        StudioCard.qml
        StudioButton.qml
        StudioSegmentedBar.qml
        StudioTextField.qml
        StudioSlider.qml
        StudioSwitch.qml
        StudioMetricTile.qml
        StudioStatusPill.qml
        StudioLoadingOverlay.qml
)

target_compile_features(app_ui PUBLIC cxx_std_20)

target_link_libraries(app_ui PUBLIC
    Qt6::Core
    Qt6::Quick
    Qt6::QuickControls2
)
