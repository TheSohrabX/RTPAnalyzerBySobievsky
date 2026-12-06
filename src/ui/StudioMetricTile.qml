import QtQuick
import QtQuick.Layouts

Rectangle {
    id: tile
    property string label: ""
    property string value: ""
    property string unit: ""
    property color accentColor: StudioTheme.accentVideo

    implicitHeight: 54
    radius: 7
    color: StudioTheme.surfaceInset
    border.color: StudioTheme.border
    border.width: 1

    Rectangle {
        width: 3
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.topMargin: 8
        anchors.bottomMargin: 8
        radius: 2
        color: tile.accentColor
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 11
        anchors.rightMargin: 8
        anchors.topMargin: 4
        anchors.bottomMargin: 4
        spacing: 1

        Text {
            text: tile.label
            color: StudioTheme.textSecondary
            font.pixelSize: 10
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                text: tile.value
                color: StudioTheme.textPrimary
                font.family: StudioTheme.monoFont
                font.pixelSize: 14
                font.bold: true
                elide: Text.ElideRight
            }

            Text {
                visible: tile.unit.length > 0
                text: tile.unit
                color: StudioTheme.textMuted
                font.pixelSize: 10
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 2
            }
        }
    }
}
