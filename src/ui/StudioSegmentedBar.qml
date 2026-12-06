pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: segRoot
    property var model: []
    property int currentIndex: 0
    property color accentColor: StudioTheme.accentVideo
    property bool interactive: true
    signal selected(int index)

    implicitHeight: 34
    radius: StudioTheme.radiusControl
    color: StudioTheme.surfaceInset
    border.color: StudioTheme.border
    border.width: 1
    clip: true

    RowLayout {
        anchors.fill: parent
        anchors.margins: 3
        spacing: 3

        Repeater {
            model: segRoot.model

            Rectangle {
                id: segItem
                required property int index
                required property var modelData
                readonly property bool isSelected: index === segRoot.currentIndex

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 0
                radius: 5
                color: isSelected
                       ? (segRoot.interactive ? segRoot.accentColor : StudioTheme.surfaceElevated)
                       : (segMouse.containsMouse && segRoot.interactive ? StudioTheme.surfaceElevated : "transparent")

                Behavior on color { ColorAnimation { duration: 110 } }

                Text {
                    id: segLabel
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, Math.max(0, parent.width - 8))
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: segItem.modelData
                    font.pixelSize: 11
                    font.weight: segItem.isSelected ? Font.DemiBold : Font.Medium
                    color: {
                        if (!segRoot.interactive) return StudioTheme.textMuted
                        return segItem.isSelected ? StudioTheme.textOnAccent : StudioTheme.textSecondary
                    }
                }

                MouseArea {
                    id: segMouse
                    anchors.fill: parent
                    enabled: segRoot.interactive
                    hoverEnabled: true
                    cursorShape: segRoot.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: segRoot.selected(segItem.index)
                }
            }
        }
    }
}
