pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import App.Ui
import App.Server.Gui

ApplicationWindow {
    id: root
    width: 960
    height: 920
    minimumWidth: 820
    minimumHeight: 760
    visible: true
    title: qsTr("RTP Broadcast Server — ACN1")
    color: StudioTheme.canvas

    StreamingServerController {
        id: serverCtrl
    }

    FileDialog {
        id: videoFileDialog
        title: qsTr("Select Pre-recorded Video File")
        nameFilters: ["Video files (*.mp4 *.mkv *.avi *.ts *.mov)", "All files (*)"]
        onAccepted: serverCtrl.videoFilePath = selectedFile.toString()
    }

    FileDialog {
        id: audioFileDialog
        title: qsTr("Select Pre-recorded Audio File")
        nameFilters: ["Audio files (*.wav *.mp3 *.ogg *.aac *.flac *.mp4)", "All files (*)"]
        onAccepted: serverCtrl.audioFilePath = selectedFile.toString()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Broadcast Header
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
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                Image {
                    source: "qrc:/app/server/assets/server_icon.png"
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    sourceSize: Qt.size(68, 68)
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }

                StudioStatusPill {
                    text: serverCtrl.isStreaming ? qsTr("ON AIR") : qsTr("STANDBY")
                    dotColor: serverCtrl.isStreaming ? StudioTheme.success : StudioTheme.textMuted
                    bgColor: serverCtrl.isStreaming ? StudioTheme.successSoft : StudioTheme.surfaceElevated
                    textColor: serverCtrl.isStreaming ? StudioTheme.success : StudioTheme.textSecondary
                    pulsing: serverCtrl.isStreaming
                }

                ColumnLayout {
                    spacing: 1
                    Layout.fillWidth: true
                    Layout.minimumWidth: 160
                    Text {
                        text: qsTr("RTP Live Broadcast Server")
                        color: StudioTheme.textPrimary
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: qsTr("%1 %2x%3 @ %4 fps (%5k) • %6 %7k")
                              .arg(serverCtrl.videoCodec).arg(serverCtrl.videoWidth).arg(serverCtrl.videoHeight)
                              .arg(serverCtrl.videoFrameRate).arg(serverCtrl.videoBitrate)
                              .arg(serverCtrl.audioCodec)
                              .arg(serverCtrl.audioCodec === "PCMU" ? 64 : serverCtrl.audioBitrate)
                        color: StudioTheme.textMuted
                        font.family: StudioTheme.monoFont
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                StudioTextField {
                    id: csvTagField
                    Layout.preferredWidth: 145
                    placeholderText: qsTr("CSV tag (S1_clean)")
                    enabled: !serverCtrl.isCsvRecording
                }

                StudioButton {
                    text: serverCtrl.isCsvRecording ? qsTr("● Stop CSV") : qsTr("Record CSV")
                    variant: "warning"
                    active: serverCtrl.isCsvRecording
                    onClicked: {
                        if (serverCtrl.isCsvRecording) serverCtrl.stopCsvRecording()
                        else serverCtrl.startCsvRecording(csvTagField.text)
                    }
                }

                StudioButton {
                    text: serverCtrl.isStreaming ? qsTr("■ Stop Streaming") : qsTr("▶ Start Streaming")
                    variant: serverCtrl.isStreaming ? "danger" : "primary"
                    accentColor: StudioTheme.accentVideo
                    enabled: !serverCtrl.isBusy
                    onClicked: {
                        if (serverCtrl.isStreaming) serverCtrl.stopStreaming()
                        else serverCtrl.startStreaming()
                    }
                }
            }
        }

        // Validation / Error Alert Banner
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: serverCtrl.lastError.length > 0 ? 40 : 0
            visible: serverCtrl.lastError.length > 0
            color: StudioTheme.dangerSoft

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                Text {
                    text: qsTr("⚠  %1").arg(serverCtrl.lastError)
                    color: StudioTheme.danger
                    font.pixelSize: StudioTheme.fontBody
                    font.weight: Font.Medium
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                StudioButton {
                    text: qsTr("Load Sample Files")
                    variant: "chip"
                    onClicked: serverCtrl.loadDefaultBenchmarkFiles()
                }

                StudioButton {
                    text: qsTr("Dismiss")
                    variant: "ghost"
                    onClicked: serverCtrl.clearError()
                }
            }
        }

        // Spacious Single-Column Console (Perfect at 960px half-screen AND fullscreen!)
        ScrollView {
            id: bodyScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            Item {
                width: bodyScroll.availableWidth
                implicitHeight: serverConsoleCol.implicitHeight + 24

                ColumnLayout {
                    id: serverConsoleCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 10

                // Compact 1-Row Network Transport Bar
                StudioCard {
                    Layout.fillWidth: true
                    title: qsTr("Network Transport")
                    subtitle: qsTr("Independent UDP RTP/RTCP Unicast")
                    accentColor: StudioTheme.success

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 220
                            spacing: 3
                            Text { text: qsTr("Destination Receiver IP"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
                            StudioTextField {
                                Layout.fillWidth: true
                                text: serverCtrl.destinationHost
                                enabled: !serverCtrl.isStreaming
                                onTextEdited: serverCtrl.destinationHost = text
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 120
                            spacing: 3
                            Text {
                                text: qsTr("Video RTP (RTCP %1)").arg(serverCtrl.videoPort + 1)
                                color: StudioTheme.textSecondary
                                font.pixelSize: 10
                            }
                            StudioTextField {
                                Layout.fillWidth: true
                                text: serverCtrl.videoPort.toString()
                                enabled: !serverCtrl.isStreaming
                                onTextEdited: {
                                    const p = parseInt(text)
                                    if (!isNaN(p) && p > 0) serverCtrl.videoPort = p
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 120
                            spacing: 3
                            Text {
                                text: qsTr("Audio RTP (RTCP %1)").arg(serverCtrl.audioPort + 1)
                                color: StudioTheme.textSecondary
                                font.pixelSize: 10
                            }
                            StudioTextField {
                                Layout.fillWidth: true
                                text: serverCtrl.audioPort.toString()
                                enabled: !serverCtrl.isStreaming
                                onTextEdited: {
                                    const p = parseInt(text)
                                    if (!isNaN(p) && p > 0) serverCtrl.audioPort = p
                                }
                            }
                        }
                    }
                }

                VideoControlCard {
                    Layout.fillWidth: true
                    controller: serverCtrl
                    onBrowseRequested: videoFileDialog.open()
                }

                AudioControlCard {
                    Layout.fillWidth: true
                    controller: serverCtrl
                    onBrowseRequested: audioFileDialog.open()
                }

                ServerTelemetryPanel {
                    Layout.fillWidth: true
                    controller: serverCtrl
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
                anchors.leftMargin: 16
                anchors.rightMargin: 16

                Text {
                    text: serverCtrl.isStreaming
                          ? qsTr("Streaming to %1  (Video %2, Audio %3)")
                            .arg(serverCtrl.destinationHost).arg(serverCtrl.videoPort).arg(serverCtrl.audioPort)
                          : qsTr("Ready — Configure media sources or click ▶ Start Streaming")
                    color: serverCtrl.isStreaming ? StudioTheme.success : StudioTheme.textMuted
                    font.pixelSize: 11
                    Layout.fillWidth: true
                }

                Text {
                    text: serverCtrl.isCsvRecording ? qsTr("● Logging CSV to experiments/") : qsTr("ACN1 • RTP/RTCP Server")
                    color: serverCtrl.isCsvRecording ? StudioTheme.warning : StudioTheme.textMuted
                    font.pixelSize: 11
                }
            }
        }
    }

    StudioLoadingOverlay {
        active: serverCtrl.isBusy
        title: serverCtrl.isStreaming ? qsTr("Stopping Broadcast Server") : qsTr("Starting Broadcast Server")
        message: serverCtrl.busyMessage
        accentColor: StudioTheme.accentVideo
    }
}
