pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtMultimedia
import App.Ui
import App.Client.Gui

ApplicationWindow {
    id: root
    width: 960
    height: 980
    minimumWidth: 840
    minimumHeight: 780
    visible: true
    title: qsTr("RTP Client & Real-Time Analyzer — ACN1")
    color: StudioTheme.canvas

    StreamingClientController {
        id: clientCtrl
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Command Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            color: StudioTheme.header

            Rectangle {
                height: 1
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                color: StudioTheme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8

                Image {
                    source: "qrc:/app/client/assets/client_icon.png"
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    sourceSize: Qt.size(68, 68)
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }

                StudioStatusPill {
                    text: clientCtrl.isListening
                          ? (clientCtrl.totalVideoPackets > 0 ? qsTr("LIVE") : qsTr("LISTENING"))
                          : qsTr("IDLE")
                    dotColor: clientCtrl.isListening
                              ? (clientCtrl.totalVideoPackets > 0 ? StudioTheme.success : StudioTheme.accentVideo)
                              : StudioTheme.textMuted
                    bgColor: clientCtrl.isListening
                             ? (clientCtrl.totalVideoPackets > 0 ? StudioTheme.successSoft : StudioTheme.accentVideoSoft)
                             : StudioTheme.surfaceElevated
                    textColor: clientCtrl.isListening
                               ? (clientCtrl.totalVideoPackets > 0 ? StudioTheme.success : StudioTheme.accentVideo)
                               : StudioTheme.textSecondary
                    pulsing: clientCtrl.isListening
                }

                ColumnLayout {
                    spacing: 1
                    Layout.fillWidth: true
                    Layout.minimumWidth: 130
                    Text {
                        text: qsTr("RTP Client & Analyzer")
                        color: StudioTheme.textPrimary
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: qsTr("Server %1  •  V:%2/%3  •  A:%4/%5")
                              .arg(clientCtrl.serverHost.length === 0 || clientCtrl.serverHost === "0.0.0.0" ? qsTr("Any") : clientCtrl.serverHost)
                              .arg(clientCtrl.videoPort).arg(clientCtrl.videoPort + 1)
                              .arg(clientCtrl.audioPort).arg(clientCtrl.audioPort + 1)
                        color: StudioTheme.textMuted
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                StudioTextField {
                    id: csvTagField
                    Layout.preferredWidth: 140
                    placeholderText: qsTr("CSV tag (S3_J30)")
                    enabled: !clientCtrl.isCsvRecording
                }

                StudioButton {
                    text: clientCtrl.isCsvRecording ? qsTr("● Stop CSV") : qsTr("Record CSV")
                    variant: "warning"
                    active: clientCtrl.isCsvRecording
                    onClicked: {
                        if (clientCtrl.isCsvRecording) clientCtrl.stopCsvRecording()
                        else clientCtrl.startCsvRecording(csvTagField.text)
                    }
                }

                StudioButton {
                    text: clientCtrl.isListening ? qsTr("■ Stop") : qsTr("▶ Listen")
                    variant: clientCtrl.isListening ? "danger" : "primary"
                    accentColor: StudioTheme.accentVideo
                    enabled: !clientCtrl.isBusy
                    onClicked: {
                        if (clientCtrl.isListening) clientCtrl.stopListening()
                        else clientCtrl.startListening()
                    }
                }
            }
        }

        // Validation / Socket Error Banner
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: clientCtrl.lastError.length > 0 ? 38 : 0
            visible: clientCtrl.lastError.length > 0
            color: StudioTheme.dangerSoft

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Text {
                    text: qsTr("⚠  %1").arg(clientCtrl.lastError)
                    color: StudioTheme.danger
                    font.pixelSize: StudioTheme.fontBody
                    font.weight: Font.Medium
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                StudioButton {
                    text: qsTr("Dismiss")
                    variant: "ghost"
                    onClicked: clientCtrl.clearError()
                }
            }
        }

        // Compact Multi-Device Network Source Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            color: StudioTheme.surface

            Rectangle {
                height: 1
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                color: StudioTheme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8

                Text {
                    text: qsTr("Server IP")
                    color: StudioTheme.textSecondary
                    font.pixelSize: 11
                }

                StudioTextField {
                    Layout.preferredWidth: 165
                    Layout.fillWidth: true
                    Layout.maximumWidth: 220
                    text: clientCtrl.serverHost
                    placeholderText: qsTr("e.g. 192.168.1.10 or 0.0.0.0")
                    enabled: !clientCtrl.isListening && !clientCtrl.isBusy
                    onTextEdited: clientCtrl.serverHost = text
                }

                StudioButton {
                    text: qsTr("Local")
                    variant: "chip"
                    active: clientCtrl.serverHost === "127.0.0.1"
                    enabled: !clientCtrl.isListening && !clientCtrl.isBusy
                    onClicked: clientCtrl.serverHost = "127.0.0.1"
                }

                StudioButton {
                    text: qsTr("Any")
                    variant: "chip"
                    active: clientCtrl.serverHost === "0.0.0.0" || clientCtrl.serverHost.length === 0
                    enabled: !clientCtrl.isListening && !clientCtrl.isBusy
                    onClicked: clientCtrl.serverHost = "0.0.0.0"
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    Layout.topMargin: 8
                    Layout.bottomMargin: 8
                    color: StudioTheme.border
                }

                Text {
                    text: qsTr("Video RTP (RTCP %1)").arg(clientCtrl.videoPort + 1)
                    color: StudioTheme.textSecondary
                    font.pixelSize: 11
                }

                StudioTextField {
                    Layout.preferredWidth: 68
                    text: clientCtrl.videoPort.toString()
                    enabled: !clientCtrl.isListening && !clientCtrl.isBusy
                    onTextEdited: {
                        const p = parseInt(text)
                        if (!isNaN(p) && p > 0) clientCtrl.videoPort = p
                    }
                }

                Text {
                    text: qsTr("Audio RTP (RTCP %1)").arg(clientCtrl.audioPort + 1)
                    color: StudioTheme.textSecondary
                    font.pixelSize: 11
                }

                StudioTextField {
                    Layout.preferredWidth: 68
                    text: clientCtrl.audioPort.toString()
                    enabled: !clientCtrl.isListening && !clientCtrl.isBusy
                    onTextEdited: {
                        const p = parseInt(text)
                        if (!isNaN(p) && p > 0) clientCtrl.audioPort = p
                    }
                }
            }
        }

        // OBS-Style Broadcast Monitor Top + Balanced Two-Row Telemetry Console Bottom
        ColumnLayout {
            id: workspace
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 10
            spacing: 8

            // 1. Hero Cinema 16:9 Video Monitor (Full Width — Always Crisp & Huge!)
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 190
                Layout.preferredHeight: 340
                radius: StudioTheme.radiusCard
                color: "#05070c"
                border.color: clientCtrl.totalVideoPackets > 0 ? "#1f3a52" : StudioTheme.border
                border.width: 1
                clip: true

                VideoOutput {
                    id: videoOutput
                    anchors.fill: parent
                    anchors.margins: 2
                    fillMode: VideoOutput.PreserveAspectFit
                    Component.onCompleted: clientCtrl.videoSink = videoOutput.videoSink
                }

                // Empty / Waiting State
                ColumnLayout {
                    anchors.centerIn: parent
                    visible: clientCtrl.totalVideoPackets === 0
                    spacing: 6

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        radius: 24
                        color: StudioTheme.surface
                        border.color: StudioTheme.border
                        Text {
                            anchors.centerIn: parent
                            text: clientCtrl.isListening ? "◎" : "▶"
                            color: clientCtrl.isListening ? StudioTheme.accentVideo : StudioTheme.textMuted
                            font.pixelSize: 20
                        }
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: clientCtrl.isListening
                              ? qsTr("Listening for %1 on UDP %2...")
                                .arg(clientCtrl.serverHost.length === 0 || clientCtrl.serverHost === "0.0.0.0" ? qsTr("any server") : clientCtrl.serverHost)
                                .arg(clientCtrl.videoPort)
                              : qsTr("Stream Monitor Idle")
                        color: StudioTheme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: clientCtrl.isListening
                              ? qsTr("Start the RTP Broadcast Server to begin live playback")
                              : qsTr("Click '▶ Listen' in the top bar to open RTP/RTCP sockets")
                        color: StudioTheme.textMuted
                        font.pixelSize: 11
                    }
                }

                // Top-Left Stream HUD
                Rectangle {
                    visible: clientCtrl.totalVideoPackets > 0
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.margins: 10
                    radius: 6
                    color: "#cc0c121c"
                    border.color: "#4438bdf8"
                    implicitWidth: hudRow.implicitWidth + 16
                    implicitHeight: 26

                    RowLayout {
                        id: hudRow
                        anchors.centerIn: parent
                        spacing: 7

                        Rectangle { Layout.preferredWidth: 7; Layout.preferredHeight: 7; radius: 4; color: StudioTheme.success }

                        Text {
                            text: qsTr("%1 (PT %2)  •  %3x%4  •  %5 FPS  •  %6 kbps")
                                  .arg(clientCtrl.activeVideoCodec)
                                  .arg(clientCtrl.activeVideoPt)
                                  .arg(clientCtrl.videoWidth)
                                  .arg(clientCtrl.videoHeight)
                                  .arg(clientCtrl.renderedVideoFps.toFixed(1))
                                  .arg(clientCtrl.videoBitrateKbps.toFixed(0))
                            color: StudioTheme.textPrimary
                            font.family: StudioTheme.monoFont
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }
                }

                // Top-Right E2E Latency Badge
                Rectangle {
                    visible: clientCtrl.totalVideoPackets > 0
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 10
                    radius: 6
                    color: "#cc0c121c"
                    border.color: "#44fbbf24"
                    implicitWidth: e2eHudText.implicitWidth + 16
                    implicitHeight: 26

                    Text {
                        id: e2eHudText
                        anchors.centerIn: parent
                        text: qsTr("E2E %1 ms").arg(clientCtrl.endToEndLatencyMs.toFixed(1))
                        color: StudioTheme.warning
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }

            // 2. Full-Width Audio Monitor & VU Meter Strip
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                radius: StudioTheme.radiusCard
                color: StudioTheme.surface
                border.color: StudioTheme.border

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 10

                    StudioStatusPill {
                        text: clientCtrl.totalAudioPackets > 0
                              ? qsTr("%1 • PT %2").arg(clientCtrl.activeAudioCodec).arg(clientCtrl.activeAudioPt)
                              : qsTr("Audio Idle")
                        dotColor: clientCtrl.totalAudioPackets > 0 ? StudioTheme.accentAudio : StudioTheme.textMuted
                        bgColor: clientCtrl.totalAudioPackets > 0 ? StudioTheme.accentAudioSoft : StudioTheme.surfaceElevated
                        textColor: clientCtrl.totalAudioPackets > 0 ? StudioTheme.accentAudio : StudioTheme.textSecondary
                    }

                    Text {
                        text: qsTr("%1 kbps  •  Jitter %2 ms  •  Loss %3%")
                              .arg(clientCtrl.audioBitrateKbps.toFixed(1))
                              .arg(clientCtrl.audioJitterMs.toFixed(2))
                              .arg(clientCtrl.audioPacketLossPercent.toFixed(2))
                        color: StudioTheme.textSecondary
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 11
                    }

                    Row {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 3
                        Repeater {
                            model: 20
                            Rectangle {
                                required property int index
                                readonly property real threshold: (index + 1) / 20.0
                                readonly property bool lit: !clientCtrl.audioMuted && clientCtrl.audioPeakLevel >= threshold * 0.6
                                width: 8
                                height: 14
                                radius: 2
                                color: lit
                                       ? (index >= 16 ? StudioTheme.danger : (index >= 12 ? StudioTheme.warning : StudioTheme.success))
                                       : StudioTheme.surfaceInset
                                border.color: StudioTheme.border
                                border.width: lit ? 0 : 1
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Text { text: qsTr("Vol"); color: StudioTheme.textSecondary; font.pixelSize: 11 }
                    StudioSlider {
                        Layout.preferredWidth: 100
                        from: 0.0
                        to: 1.0
                        value: clientCtrl.audioVolume
                        accentColor: StudioTheme.accentAudio
                        onMoved: clientCtrl.audioVolume = value
                    }

                    StudioButton {
                        text: clientCtrl.audioMuted ? qsTr("Unmute") : qsTr("Mute")
                        variant: "chip"
                        active: clientCtrl.audioMuted
                        accentColor: StudioTheme.danger
                        onClicked: clientCtrl.audioMuted = !clientCtrl.audioMuted
                    }
                }
            }

            // 3. Exact 48% / 52% Row: Jitter Buffer Control | ACN1 Section 5 KPI Grid
            Item {
                id: midRow
                Layout.fillWidth: true
                implicitHeight: Math.max(jitterPanel.implicitHeight, metricsCard.implicitHeight)

                JitterBufferPanel {
                    id: jitterPanel
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: Math.floor((parent.width - 10) * 0.48)
                    controller: clientCtrl
                }

                StudioCard {
                    id: metricsCard
                    anchors.left: jitterPanel.right
                    anchors.leftMargin: 10
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    title: qsTr("Performance Metrics")
                    subtitle: qsTr("Total Throughput: %1 kbps").arg(clientCtrl.totalThroughputKbps.toFixed(1))
                    accentColor: StudioTheme.warning

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 6
                        rowSpacing: 6

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("End-to-End Latency")
                            value: clientCtrl.endToEndLatencyMs.toFixed(1)
                            unit: "ms"
                            accentColor: StudioTheme.accentVideo
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("Packet Loss Rate")
                            value: clientCtrl.videoPacketLossPercent.toFixed(2)
                            unit: "%"
                            accentColor: clientCtrl.videoPacketLossPercent > 0.5 ? StudioTheme.danger : StudioTheme.success
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("Interarrival Jitter")
                            value: clientCtrl.videoJitterMs.toFixed(2)
                            unit: "ms"
                            accentColor: StudioTheme.warning
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("Bitrate (V / A)")
                            value: qsTr("%1 / %2")
                                   .arg(clientCtrl.videoBitrateKbps.toFixed(0))
                                   .arg(clientCtrl.audioBitrateKbps.toFixed(1))
                            unit: "kbps"
                            accentColor: StudioTheme.success
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("RTP Packet Rate (V+A)")
                            value: qsTr("%1 + %2").arg(clientCtrl.videoPacketRatePps.toFixed(0)).arg(clientCtrl.audioPacketRatePps.toFixed(0))
                            unit: "pkt/s"
                            accentColor: StudioTheme.accentAudio
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("Rendered Frame Rate")
                            value: clientCtrl.renderedVideoFps.toFixed(1)
                            unit: "FPS"
                            accentColor: StudioTheme.accentVideo
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("RTCP SR / RR")
                            value: qsTr("%1 / %2").arg(clientCtrl.rtcpSrReceived).arg(clientCtrl.rtcpRrSent)
                            accentColor: StudioTheme.success
                        }

                        StudioMetricTile {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            implicitHeight: 44
                            label: qsTr("Client CPU Usage")
                            value: clientCtrl.clientCpuPercent.toFixed(1)
                            unit: "%"
                            accentColor: clientCtrl.clientCpuPercent > 75 ? StudioTheme.warning : StudioTheme.textSecondary
                        }
                    }
                }
            }

            // 4. Exact 62% / 38% Row: Live Telemetry Graphs | Protocol & Codec Transition Log
            Item {
                id: bottomRow
                Layout.fillWidth: true
                Layout.preferredHeight: 235
                Layout.minimumHeight: 215

                TelemetryChartsPanel {
                    id: chartsPanel
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: Math.floor((parent.width - 10) * 0.62)
                    controller: clientCtrl
                }

                StudioCard {
                    anchors.left: chartsPanel.right
                    anchors.leftMargin: 10
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    expandBody: true
                    title: qsTr("Event Log")
                    subtitle: qsTr("Codec / PT / RTCP")
                    accentColor: StudioTheme.accentAudio

                    headerExtra: StudioButton {
                        text: qsTr("Clear")
                        variant: "chip"
                        implicitHeight: 22
                        implicitWidth: 50
                        onClicked: clientCtrl.clearEventLog()
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 6
                        color: StudioTheme.surfaceInset
                        border.color: StudioTheme.border
                        clip: true

                        ListView {
                            anchors.fill: parent
                            anchors.margins: 7
                            spacing: 3
                            model: clientCtrl.eventLog
                            delegate: Text {
                                required property string modelData
                                width: ListView.view.width
                                text: modelData
                                font.family: StudioTheme.monoFont
                                font.pixelSize: 10
                                wrapMode: Text.WrapAnywhere
                                color: modelData.indexOf("switched") >= 0
                                       ? StudioTheme.accentVideo
                                       : (modelData.indexOf("RTCP SR") >= 0
                                          ? StudioTheme.success
                                          : (modelData.indexOf("resized") >= 0 ? StudioTheme.warning : StudioTheme.textSecondary))
                            }
                        }
                    }
                }
            }
        }

        // Bottom Status Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            color: StudioTheme.header

            Rectangle {
                height: 1
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                color: StudioTheme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14

                Text {
                    text: clientCtrl.isListening
                          ? qsTr("Receiving  •  Video Packets: %1  •  Audio Packets: %2")
                            .arg(clientCtrl.totalVideoPackets).arg(clientCtrl.totalAudioPackets)
                          : qsTr("Idle — Ready to listen on UDP 5004 (Video) & 5006 (Audio)")
                    color: clientCtrl.isListening ? StudioTheme.success : StudioTheme.textMuted
                    font.pixelSize: 11
                    Layout.fillWidth: true
                }

                Text {
                    text: clientCtrl.isCsvRecording ? qsTr("● Logging CSV to experiments/") : qsTr("ACN1 • RTP/RTCP Client")
                    color: clientCtrl.isCsvRecording ? StudioTheme.warning : StudioTheme.textMuted
                    font.pixelSize: 11
                }
            }
        }
    }

    StudioLoadingOverlay {
        active: clientCtrl.isBusy
        title: clientCtrl.isListening ? qsTr("Stopping RTP Receiver") : qsTr("Starting RTP Receiver")
        message: clientCtrl.busyMessage
        accentColor: StudioTheme.accentAudio
    }
}
