import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Dialogs
import App.Server.Gui

ApplicationWindow {
    id: root
    width: 960
    height: 720
    minimumWidth: 800
    minimumHeight: 620
    visible: true
    title: qsTr("RTP Streamer Server - Sobievsky make it with ❤️")
    color: "#202020"

    StreamingServerController {
        id: controller
    }

    FileDialog {
        id: videoFileDialog
        title: qsTr("Select Pre-recorded Video File")
        nameFilters: ["Video files (*.mp4 *.mkv *.avi *.ts *.mov)", "All files (*)"]
        onAccepted: {
            controller.videoFilePath = selectedFile.toString().replace("file:///", "")
        }
    }

    FileDialog {
        id: audioFileDialog
        title: qsTr("Select Pre-recorded Audio File")
        nameFilters: ["Audio files (*.wav *.mp3 *.ogg *.aac *.flac)", "All files (*)"]
        onAccepted: {
            controller.audioFilePath = selectedFile.toString().replace("file:///", "")
        }
    }

    // Header Bar
    Rectangle {
        id: headerBar
        height: 60
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        color: "#2d2d2d"

        Rectangle {
            height: 1
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            color: "#383838"
        }

        Label {
            text: qsTr("RTP Live Streamer Server")
            font.pixelSize: 20
            font.weight: Font.DemiBold
            color: "#ffffff"
            anchors.left: parent.left
            anchors.leftMargin: 24
            anchors.verticalCenter: parent.verticalCenter
        }

        Button {
            id: streamBtn
            text: controller.isStreaming ? qsTr("Stop Streaming") : qsTr("Start Streaming")
            highlighted: !controller.isStreaming
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            onClicked: {
                if (controller.isStreaming) {
                    controller.stopStreaming()
                } else {
                    controller.startStreaming()
                }
            }
        }
    }

    // Scrollable Main Content
    ScrollView {
        id: mainScroll
        anchors.top: headerBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: statusBar.top
        anchors.margins: 20
        clip: true

        Item {
            width: mainScroll.width - 24
            implicitHeight: contentColumn.implicitHeight + 40

            Column {
                id: contentColumn
                width: parent.width
                spacing: 20

                // Card 1: Network Destination
                Rectangle {
                    width: parent.width
                    implicitHeight: netCol.implicitHeight + 32
                    radius: 8
                    color: "#2b2b2b"
                    border.color: "#383838"

                    Column {
                        id: netCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Label {
                            text: qsTr("Network Destination")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: "#60cdff"
                        }

                        Row {
                            spacing: 16
                            width: parent.width

                            Column {
                                spacing: 6
                                width: (parent.width - 32) * 0.5
                                Label { text: qsTr("Target Receiver IP / Host"); color: "#cccccc"; font.pixelSize: 12 }
                                TextField {
                                    width: parent.width
                                    text: controller.destinationHost
                                    enabled: !controller.isStreaming
                                    onTextChanged: controller.destinationHost = text
                                }
                            }

                            Column {
                                spacing: 6
                                width: (parent.width - 32) * 0.25
                                Label { text: qsTr("Video Port (RTP/RTCP)"); color: "#cccccc"; font.pixelSize: 12 }
                                TextField {
                                    width: parent.width
                                    text: controller.videoPort.toString()
                                    enabled: !controller.isStreaming
                                    onTextChanged: {
                                        const p = parseInt(text)
                                        if (!isNaN(p)) controller.videoPort = p
                                    }
                                }
                            }

                            Column {
                                spacing: 6
                                width: (parent.width - 32) * 0.25
                                Label { text: qsTr("Audio Port (RTP/RTCP)"); color: "#cccccc"; font.pixelSize: 12 }
                                TextField {
                                    width: parent.width
                                    text: controller.audioPort.toString()
                                    enabled: !controller.isStreaming
                                    onTextChanged: {
                                        const p = parseInt(text)
                                        if (!isNaN(p)) controller.audioPort = p
                                    }
                                }
                            }
                        }
                    }
                }

                // Card 2: Video Configuration
                Rectangle {
                    width: parent.width
                    implicitHeight: videoCol.implicitHeight + 32
                    radius: 8
                    color: "#2b2b2b"
                    border.color: "#383838"

                    Column {
                        id: videoCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Label {
                            text: qsTr("Video Stream Configuration")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: "#60cdff"
                        }

                        Row {
                            spacing: 24
                            RadioButton {
                                text: qsTr("Physical Webcam")
                                checked: controller.videoSourceType === 0
                                enabled: !controller.isStreaming
                                onClicked: controller.videoSourceType = 0
                            }
                            RadioButton {
                                text: qsTr("Pre-recorded Video File")
                                checked: controller.videoSourceType === 1
                                enabled: !controller.isStreaming
                                onClicked: controller.videoSourceType = 1
                            }
                        }

                        Row {
                            visible: controller.videoSourceType === 1
                            spacing: 12
                            width: parent.width

                            TextField {
                                width: parent.width - 120
                                placeholderText: qsTr("Path to video file (.mp4, .mkv, etc.)")
                                text: controller.videoFilePath
                                enabled: !controller.isStreaming
                                onTextChanged: controller.videoFilePath = text
                            }

                            Button {
                                width: 108
                                text: qsTr("Browse...")
                                enabled: !controller.isStreaming
                                onClicked: videoFileDialog.open()
                            }
                        }

                        Row {
                            spacing: 24
                            width: parent.width

                            Column {
                                spacing: 6
                                width: (parent.width - 48) * 0.34
                                Label { text: qsTr("Video Codec (Dynamic)"); color: "#cccccc"; font.pixelSize: 12 }
                                ComboBox {
                                    width: parent.width
                                    model: ["H264", "VP8"]
                                    currentIndex: (controller.videoCodec === "VP8") ? 1 : 0
                                    onActivated: (index) => {
                                        controller.videoCodec = (index === 1) ? "VP8" : "H264"
                                    }
                                }
                            }

                            Column {
                                spacing: 6
                                width: (parent.width - 48) * 0.33
                                Label { text: qsTr("Video Resolution (Dynamic)"); color: "#cccccc"; font.pixelSize: 12 }
                                ComboBox {
                                    width: parent.width
                                    model: ["FHD1080", "HD720", "SD480"]
                                    // currentIndex: (controller.videoWidth === 480) ? 1 : 0
                                    onActivated: function (index) {
                                        switch (index)
                                        {
                                        case 0:
                                            controller.setVideoResolution(1920, 1080)
                                            break

                                            case 1:
                                            controller.setVideoResolution(1280, 720)
                                            break

                                            case 2:
                                            controller.setVideoResolution(640, 480)
                                            break

                                            default:
                                            break
                                        }
                                    }
                                }
                            }

                            Column {
                                spacing: 6
                                width: (parent.width - 48) * 0.33
                                Label { text: qsTr("Video Frame Rate (Dynamic)"); color: "#cccccc"; font.pixelSize: 12 }
                                ComboBox {
                                    width: parent.width
                                    model: ["30fps", "20fps", "15fps", "10fps"]
                                    // currentIndex: (controller.videoWidth === 480) ? 1 : 0
                                    onActivated: function (index) {
                                        switch (index)
                                        {
                                        case 0:
                                            controller.videoFrameRate = 30
                                            break

                                            case 1:
                                            controller.videoFrameRate = 20
                                            break

                                            case 2:
                                            controller.videoFrameRate = 15
                                            break

                                            case 3:
                                            controller.videoFrameRate = 10
                                            break

                                            default:
                                            break
                                        }
                                    }
                                }
                            }
                        }

                        Column {
                            spacing: 6
                            width: (parent.width)
                            Row {
                                width: parent.width
                                Label { text: qsTr("Video Target Bitrate: "); color: "#cccccc"; font.pixelSize: 12 }
                                Label {
                                    text: controller.videoBitrate + " kbps"
                                    color: "#60cdff"
                                    font.bold: true
                                    font.pixelSize: 12
                                }
                            }
                            Slider {
                                width: parent.width
                                from: 500
                                to: 8000
                                stepSize: 100
                                value: controller.videoBitrate
                                onMoved: controller.videoBitrate = Math.round(value)
                            }
                        }
                    }
                }

                // Card 3: Audio Configuration
                Rectangle {
                    width: parent.width
                    implicitHeight: audioCol.implicitHeight + 32
                    radius: 8
                    color: "#2b2b2b"
                    border.color: "#383838"

                    Column {
                        id: audioCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Label {
                            text: qsTr("Audio Stream Configuration")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: "#60cdff"
                        }

                        Row {
                            spacing: 24
                            RadioButton {
                                text: qsTr("Live Microphone")
                                checked: controller.audioSourceType === 0
                                enabled: !controller.isStreaming
                                onClicked: controller.audioSourceType = 0
                            }
                            RadioButton {
                                text: qsTr("Pre-recorded Audio File")
                                checked: controller.audioSourceType === 1
                                enabled: !controller.isStreaming
                                onClicked: controller.audioSourceType = 1
                            }
                        }

                        Row {
                            visible: controller.audioSourceType === 1
                            spacing: 12
                            width: parent.width

                            TextField {
                                width: parent.width - 120
                                placeholderText: qsTr("Path to audio file (.wav, .mp3, etc.)")
                                text: controller.audioFilePath
                                enabled: !controller.isStreaming
                                onTextChanged: controller.audioFilePath = text
                            }

                            Button {
                                width: 108
                                text: qsTr("Browse...")
                                enabled: !controller.isStreaming
                                onClicked: audioFileDialog.open()
                            }
                        }

                        Row {
                            spacing: 24
                            width: parent.width

                            Column {
                                spacing: 6
                                width: (parent.width - 24) * 0.35
                                Label { text: qsTr("Audio Codec (Dynamic)"); color: "#cccccc"; font.pixelSize: 12 }
                                ComboBox {
                                    width: parent.width
                                    model: ["Opus", "PCMU"]
                                    currentIndex: (controller.audioCodec === "PCMU") ? 1 : 0
                                    onActivated: (index) => {
                                        controller.audioCodec = (index === 1) ? "PCMU" : "Opus"
                                    }
                                }
                            }

                            Column {
                                spacing: 6
                                width: (parent.width - 24) * 0.65
                                Row {
                                    width: parent.width
                                    Label { text: qsTr("Audio Target Bitrate: "); color: "#cccccc"; font.pixelSize: 12 }
                                    Label {
                                        text: controller.audioBitrate + " kbps"
                                        color: "#60cdff"
                                        font.bold: true
                                        font.pixelSize: 12
                                    }
                                }
                                Slider {
                                    width: parent.width
                                    from: 16
                                    to: 256
                                    stepSize: 8
                                    value: controller.audioBitrate
                                    onMoved: controller.audioBitrate = Math.round(value)
                                }
                            }
                        }
                    }
                }

                // Card 4: Telemetry Dashboard
                Rectangle {
                    width: parent.width
                    implicitHeight: telemCol.implicitHeight + 32
                    radius: 8
                    color: "#2b2b2b"
                    border.color: "#383838"

                    Column {
                        id: telemCol
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Label {
                            text: qsTr("Transmission Telemetry & Statistics")
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: "#60cdff"
                        }

                        Row {
                            spacing: 20
                            width: parent.width

                            Rectangle {
                                width: (parent.width - 40) / 3
                                height: 70
                                radius: 6
                                color: "#202020"

                                Column {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    Label { text: qsTr("Total RTP Packets"); font.pixelSize: 11; color: "#888888" }
                                    Label {
                                        text: controller.totalPacketsSent.toString()
                                        font.pixelSize: 18
                                        font.bold: true
                                        color: "#ffffff"
                                    }
                                }
                            }

                            Rectangle {
                                width: (parent.width - 40) / 3
                                height: 70
                                radius: 6
                                color: "#202020"

                                Column {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    Label { text: qsTr("Total Data Transmitted"); font.pixelSize: 11; color: "#888888" }
                                    Label {
                                        text: (controller.totalBytesSent / (1024 * 1024)).toFixed(2) + " MB"
                                        font.pixelSize: 18
                                        font.bold: true
                                        color: "#ffffff"
                                    }
                                }
                            }

                            Rectangle {
                                width: (parent.width - 40) / 3
                                height: 70
                                radius: 6
                                color: "#202020"

                                Column {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    Label { text: qsTr("Effective Out Rate"); font.pixelSize: 11; color: "#888888" }
                                    Label {
                                        text: controller.currentBitrateKbps.toFixed(1) + " kbps"
                                        font.pixelSize: 18
                                        font.bold: true
                                        color: "#60cdff"
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Status Footer Bar
    Rectangle {
        id: statusBar
        height: 36
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        color: "#252525"

        Rectangle {
            height: 1
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            color: "#383838"
        }

        Row {
            anchors.left: parent.left
            anchors.leftMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Rectangle {
                width: 10
                height: 10
                radius: 5
                color: controller.isStreaming ? "#6ccb5f" : "#888888"
                anchors.verticalCenter: parent.verticalCenter
            }

            Label {
                text: controller.isStreaming ? qsTr("Streaming Active") : qsTr("Server Idle")
                font.pixelSize: 12
                color: controller.isStreaming ? "#6ccb5f" : "#aaaaaa"
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        Label {
            text: qsTr("RTP Live Streaming Server | FluentWinUI3 Dark")
            font.pixelSize: 11
            color: "#666666"
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
