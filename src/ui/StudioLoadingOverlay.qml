pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Item {
    id: overlay
    property bool active: false
    property string title: qsTr("Please Wait")
    property string message: qsTr("Initializing...")
    property color accentColor: StudioTheme.accentVideo

    anchors.fill: parent
    z: 999
    opacity: overlay.active ? 1.0 : 0.0
    visible: opacity > 0.01

    Behavior on opacity {
        NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
    }

    Rectangle {
        anchors.fill: parent
        color: "#c4070b12"
    }

    MouseArea {
        anchors.fill: parent
        enabled: overlay.active
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onWheel: (wheel) => { wheel.accepted = true }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 360)
        implicitHeight: contentCol.implicitHeight + 36
        radius: 12
        color: StudioTheme.surface
        border.color: StudioTheme.borderHover
        border.width: 1

        Rectangle {
            height: 3
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            radius: 2
            color: overlay.accentColor
        }

        ColumnLayout {
            id: contentCol
            anchors.centerIn: parent
            width: parent.width - 40
            spacing: 12

            Item {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 52
                Layout.preferredHeight: 52

                Rectangle {
                    anchors.fill: parent
                    radius: 26
                    color: "transparent"
                    border.color: StudioTheme.border
                    border.width: 2
                }

                Item {
                    id: spinnerOrbit
                    anchors.fill: parent

                    RotationAnimator on rotation {
                        from: 0
                        to: 360
                        duration: 950
                        loops: Animation.Infinite
                        running: overlay.active
                    }

                    Repeater {
                        model: 12
                        Rectangle {
                            required property int index
                            readonly property real angleRad: (index * 30.0) * Math.PI / 180.0
                            readonly property real orbitRadius: 20.0
                            readonly property real dotSize: 3.5 + (index / 11.0) * 3.5
                            width: dotSize
                            height: dotSize
                            radius: dotSize / 2.0
                            x: (spinnerOrbit.width / 2.0) + Math.cos(angleRad) * orbitRadius - (width / 2.0)
                            y: (spinnerOrbit.height / 2.0) + Math.sin(angleRad) * orbitRadius - (height / 2.0)
                            color: Qt.rgba(overlay.accentColor.r, overlay.accentColor.g, overlay.accentColor.b,
                                           0.14 + (index / 11.0) * 0.86)
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: overlay.title
                color: StudioTheme.textPrimary
                font.pixelSize: 15
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: overlay.message
                color: StudioTheme.textSecondary
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
        }
    }
}
