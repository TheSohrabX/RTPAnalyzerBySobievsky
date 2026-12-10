import QtQuick
import QtQuick.Layouts
import App.Ui

StudioCard {
    id: panel
    required property var controller

    title: qsTr("Live Telemetry & RTCP Receiver Feedback")
    subtitle: qsTr("SSRC Video 0x10203040 • Audio 0x50607080 • Wireshark: udp.port >= %1 && udp.port <= %2")
              .arg(panel.controller.videoPort).arg(panel.controller.audioPort + 1)
    accentColor: StudioTheme.success

    // Hero Bitrate + Server CPU Bar
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 62
        radius: 7
        color: StudioTheme.surfaceInset
        border.color: StudioTheme.border

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 16

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    text: qsTr("Effective Outgoing Bitrate")
                    color: StudioTheme.textSecondary
                    font.pixelSize: 10
                }
                RowLayout {
                    spacing: 8
                    Text {
                        text: qsTr("%1 kbps").arg(panel.controller.currentBitrateKbps.toFixed(1))
                        color: StudioTheme.accentVideo
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 20
                        font.bold: true
                    }
                    Text {
                        text: qsTr("Video: %1 kbps   |   Audio: %2 kbps")
                              .arg(panel.controller.videoBitrateActualKbps.toFixed(1))
                              .arg(panel.controller.audioBitrateActualKbps.toFixed(1))
                        color: StudioTheme.textMuted
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                    }
                }
            }

            Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; Layout.topMargin: 10; Layout.bottomMargin: 10; color: StudioTheme.border }

            ColumnLayout {
                Layout.preferredWidth: 110
                spacing: 1
                Text { text: qsTr("Server CPU"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
                Text {
                    text: qsTr("%1 %").arg(panel.controller.serverCpuPercent.toFixed(1))
                    color: panel.controller.serverCpuPercent > 75 ? StudioTheme.warning : StudioTheme.success
                    font.family: StudioTheme.monoFont
                    font.pixelSize: 18
                    font.bold: true
                }
            }
        }
    }

    // 3x2 Full-Width Balanced KPI Grid
    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: 8
        rowSpacing: 8

        StudioMetricTile {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            label: qsTr("Total RTP Packets")
            value: panel.controller.totalPacketsSent.toString()
            accentColor: StudioTheme.accentVideo
        }

        StudioMetricTile {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            label: qsTr("Packet Rate (V / A)")
            value: qsTr("%1 / %2").arg(panel.controller.videoPacketRatePps.toFixed(0)).arg(panel.controller.audioPacketRatePps.toFixed(0))
            unit: "pkt/s"
            accentColor: StudioTheme.accentAudio
        }

        StudioMetricTile {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            label: qsTr("Total Transmitted")
            value: (panel.controller.totalBytesSent / (1024 * 1024)).toFixed(2)
            unit: "MB"
            accentColor: StudioTheme.success
        }

        StudioMetricTile {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            label: qsTr("RTCP Remote Loss (V / A)")
            value: qsTr("%1 / %2")
                   .arg(panel.controller.remoteLossPercent.toFixed(1))
                   .arg(panel.controller.audioRemoteLossPercent.toFixed(1))
            unit: "%"
            accentColor: (panel.controller.remoteLossPercent > 0.5 || panel.controller.audioRemoteLossPercent > 0.5)
                         ? StudioTheme.danger
                         : StudioTheme.success
        }

        StudioMetricTile {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            label: qsTr("RTCP Remote Jitter (V / A)")
            value: qsTr("%1 / %2")
                   .arg(panel.controller.remoteJitterMs.toFixed(1))
                   .arg(panel.controller.audioRemoteJitterMs.toFixed(1))
            unit: "ms"
            accentColor: StudioTheme.warning
        }

        StudioMetricTile {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            label: qsTr("RTCP Round-Trip Time")
            value: panel.controller.roundTripTimeMs.toFixed(1)
            unit: "ms"
            accentColor: StudioTheme.accentVideo
        }
    }
}
