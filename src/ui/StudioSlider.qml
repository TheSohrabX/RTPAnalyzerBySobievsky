import QtQuick
import QtQuick.Controls.Basic

Slider {
    id: slider
    property color accentColor: StudioTheme.accentVideo
    implicitHeight: 26

    background: Rectangle {
        x: slider.leftPadding
        y: slider.topPadding + (slider.availableHeight - height) / 2
        width: slider.availableWidth
        height: 5
        radius: 3
        color: StudioTheme.border

        Rectangle {
            width: slider.visualPosition * parent.width
            height: parent.height
            radius: 3
            color: slider.enabled ? slider.accentColor : StudioTheme.textMuted
        }
    }

    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: slider.topPadding + (slider.availableHeight - height) / 2
        width: 16
        height: 16
        radius: 8
        color: slider.pressed ? "#ffffff" : (slider.enabled ? slider.accentColor : StudioTheme.textMuted)
        border.color: "#0b0f17"
        border.width: 2
    }
}
