pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import App.Ui

StudioCard {
    id: panel
    required property var controller
    readonly property var presets: [20, 50, 100, 200, 500]

    title: qsTr("Jitter Buffer")
    subtitle: qsTr("Target: %1 ms  •  Live Adjustable").arg(panel.controller.jitterBufferMs)
    accentColor: StudioTheme.accentVideo

    StudioSegmentedBar {
        Layout.fillWidth: true
        model: ["20 ms", "50 ms", "100 ms", "200 ms", "500 ms"]
        currentIndex: {
            const idx = panel.presets.indexOf(panel.controller.jitterBufferMs)
            return idx >= 0 ? idx : -1
        }
        accentColor: StudioTheme.accentVideo
        onSelected: (idx) => panel.controller.jitterBufferMs = panel.presets[idx]
    }

    StudioSlider {
        Layout.fillWidth: true
        from: 20
        to: 500
        stepSize: 10
        value: panel.controller.jitterBufferMs
        accentColor: StudioTheme.accentVideo
        onMoved: panel.controller.jitterBufferMs = Math.round(value)
    }

    // Visual Occupancy Gauge
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 5

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Occupancy: %1 ms  (%2 pkts)")
                      .arg(panel.controller.bufferOccupancyMs.toFixed(1))
                      .arg(panel.controller.bufferQueuedPackets)
                color: StudioTheme.textSecondary
                font.family: StudioTheme.monoFont
                font.pixelSize: 11
                Layout.fillWidth: true
            }
            Text {
                text: qsTr("%1%").arg(panel.controller.bufferOccupancyPercent.toFixed(0))
                font.family: StudioTheme.monoFont
                font.pixelSize: 12
                font.bold: true
                color: panel.controller.bufferOccupancyPercent < 20
                       ? StudioTheme.danger
                       : (panel.controller.bufferOccupancyPercent > 125 ? StudioTheme.warning : StudioTheme.success)
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 8
            radius: 4
            color: StudioTheme.surfaceInset
            border.color: StudioTheme.border

            Rectangle {
                height: parent.height - 2
                y: 1
                x: 1
                width: Math.max(0, (parent.width - 2) * Math.min(1.0, panel.controller.bufferOccupancyPercent / 100.0))
                radius: 3
                color: panel.controller.bufferOccupancyPercent < 20
                       ? StudioTheme.danger
                       : (panel.controller.bufferOccupancyPercent > 125 ? StudioTheme.warning : StudioTheme.accentVideo)

                Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            }
        }
    }

    // Diagnostic counter pills
    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        Repeater {
            model: [
                { k: qsTr("Underflows"), v: panel.controller.bufferUnderflowCount, c: panel.controller.bufferUnderflowCount > 0 ? StudioTheme.danger : StudioTheme.textSecondary },
                { k: qsTr("Late"), v: panel.controller.bufferLateDropCount, c: panel.controller.bufferLateDropCount > 0 ? StudioTheme.warning : StudioTheme.textSecondary },
                { k: qsTr("Reordered"), v: panel.controller.bufferReorderedCount, c: StudioTheme.accentVideo },
                { k: qsTr("Flushed"), v: panel.controller.bufferFlushedCount, c: StudioTheme.accentAudio }
            ]

            Rectangle {
                id: diagTile
                required property var modelData
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredHeight: 36
                radius: 6
                color: StudioTheme.surfaceInset
                border.color: StudioTheme.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 0
                    Text {
                        text: diagTile.modelData.k
                        color: StudioTheme.textMuted
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                        Layout.fillWidth: true
                    }
                    Text {
                        text: diagTile.modelData.v.toString()
                        color: diagTile.modelData.c
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 12
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }

    StudioSwitch {
        text: qsTr("Flush stale packets on codec / PT switch")
        checked: panel.controller.flushOnCodecSwitch
        accentColor: StudioTheme.accentVideo
        onToggled: panel.controller.flushOnCodecSwitch = checked
    }
}
