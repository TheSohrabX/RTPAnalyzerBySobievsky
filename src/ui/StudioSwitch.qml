import QtQuick
import QtQuick.Controls.Basic

Switch {
    id: sw
    property color accentColor: StudioTheme.accentVideo
    implicitHeight: 28

    indicator: Rectangle {
        implicitWidth: 38
        implicitHeight: 20
        x: sw.leftPadding
        y: (parent.height - height) / 2
        radius: 10
        color: sw.checked ? sw.accentColor : StudioTheme.surfaceInset
        border.color: sw.checked ? sw.accentColor : StudioTheme.borderHover
        border.width: 1

        Rectangle {
            x: sw.checked ? parent.width - width - 3 : 3
            y: 3
            width: 14
            height: 14
            radius: 7
            color: sw.checked ? StudioTheme.textOnAccent : StudioTheme.textSecondary

            Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
        }
    }

    contentItem: Text {
        text: sw.text
        color: sw.enabled ? StudioTheme.textPrimary : StudioTheme.textMuted
        font.pixelSize: StudioTheme.fontBody
        verticalAlignment: Text.AlignVCenter
        leftPadding: sw.indicator.width + sw.spacing + 4
    }
}
