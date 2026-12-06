import QtQuick
import QtQuick.Layouts

Rectangle {
    id: pill
    property string text: ""
    property color dotColor: StudioTheme.textMuted
    property color bgColor: StudioTheme.surfaceElevated
    property color textColor: StudioTheme.textPrimary
    property bool pulsing: false

    implicitWidth: pillRow.implicitWidth + 18
    implicitHeight: 26
    radius: StudioTheme.radiusPill
    color: pill.bgColor
    border.color: Qt.rgba(pill.dotColor.r, pill.dotColor.g, pill.dotColor.b, 0.35)
    border.width: 1

    RowLayout {
        id: pillRow
        anchors.centerIn: parent
        spacing: 6

        Rectangle {
            id: dot
            Layout.preferredWidth: 8
            Layout.preferredHeight: 8
            radius: 4
            color: pill.dotColor

            SequentialAnimation on opacity {
                running: pill.pulsing && pill.visible
                loops: Animation.Infinite
                NumberAnimation { from: 1.0; to: 0.3; duration: 650; easing.type: Easing.InOutSine }
                NumberAnimation { from: 0.3; to: 1.0; duration: 650; easing.type: Easing.InOutSine }
            }
        }

        Text {
            text: pill.text
            color: pill.textColor
            font.pixelSize: StudioTheme.fontCaption
            font.weight: Font.DemiBold
        }
    }
}
