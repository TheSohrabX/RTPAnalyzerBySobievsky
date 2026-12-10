pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import App.Ui

StudioCard {
    id: card
    required property var controller
    signal browseRequested()

    title: qsTr("Video Stream")
    subtitle: qsTr("RTP Port %1 • PT 96 (H.264) / PT 97 (VP8)").arg(card.controller.videoPort)
    accentColor: StudioTheme.accentVideo

    RowLayout {
        Layout.fillWidth: true
        spacing: 10

        StudioSegmentedBar {
            Layout.fillWidth: true
            model: [qsTr("Physical Webcam"), qsTr("Pre-recorded Video File (Loop)")]
            currentIndex: card.controller.videoSourceType
            interactive: !card.controller.isStreaming
            accentColor: StudioTheme.accentVideo
            onSelected: (idx) => card.controller.videoSourceType = idx
        }

        StudioStatusPill {
            visible: card.controller.videoSourceType === 1
            text: card.controller.videoFileExists ? qsTr("File Ready") : qsTr("No File")
            dotColor: card.controller.videoFileExists ? StudioTheme.success : StudioTheme.danger
            bgColor: card.controller.videoFileExists ? StudioTheme.successSoft : StudioTheme.dangerSoft
            textColor: card.controller.videoFileExists ? StudioTheme.success : StudioTheme.danger
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: card.controller.videoSourceType === 1
        spacing: 8

        StudioTextField {
            Layout.fillWidth: true
            placeholderText: qsTr("Select a video file (.mp4, .mkv, .avi) or click Sample")
            text: card.controller.videoFilePath
            enabled: !card.controller.isStreaming
            onTextEdited: card.controller.videoFilePath = text
        }

        StudioButton {
            text: qsTr("Browse...")
            enabled: !card.controller.isStreaming
            onClicked: card.browseRequested()
        }

        StudioButton {
            text: qsTr("Load Sample")
            variant: "chip"
            enabled: !card.controller.isStreaming
            onClicked: card.controller.loadDefaultBenchmarkFiles()
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: 10
        rowSpacing: 6

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4
            Text { text: qsTr("Codec (Live)"); color: StudioTheme.textSecondary; font.pixelSize: StudioTheme.fontCaption }
            StudioSegmentedBar {
                Layout.fillWidth: true
                model: ["H.264", "VP8"]
                currentIndex: card.controller.videoCodec === "VP8" ? 1 : 0
                accentColor: StudioTheme.accentVideo
                onSelected: (idx) => card.controller.videoCodec = (idx === 1) ? "VP8" : "H264"
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4
            Text { text: qsTr("Resolution (Live)"); color: StudioTheme.textSecondary; font.pixelSize: StudioTheme.fontCaption }
            StudioSegmentedBar {
                Layout.fillWidth: true
                model: ["480p", "720p", "1080p"]
                currentIndex: card.controller.videoWidth >= 1920 ? 2 : (card.controller.videoWidth >= 1280 ? 1 : 0)
                accentColor: StudioTheme.accentVideo
                onSelected: (idx) => {
                    if (idx === 2) card.controller.setVideoResolution(1920, 1080)
                    else if (idx === 1) card.controller.setVideoResolution(1280, 720)
                    else card.controller.setVideoResolution(640, 480)
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4
            Text { text: qsTr("Frame Rate (Live)"); color: StudioTheme.textSecondary; font.pixelSize: StudioTheme.fontCaption }
            StudioSegmentedBar {
                Layout.fillWidth: true
                model: ["15 fps", "30 fps"]
                currentIndex: card.controller.videoFrameRate === 15 ? 0 : 1
                accentColor: StudioTheme.accentVideo
                onSelected: (idx) => card.controller.videoFrameRate = (idx === 0) ? 15 : 30
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: qsTr("Target Bitrate")
                color: StudioTheme.textSecondary
                font.pixelSize: StudioTheme.fontCaption
            }

            Text {
                text: qsTr("%1 kbps").arg(card.controller.videoBitrate)
                color: StudioTheme.accentVideo
                font.family: StudioTheme.monoFont
                font.pixelSize: 14
                font.bold: true
                Layout.fillWidth: true
            }

            Repeater {
                model: [500, 1000, 2000, 4000]
                StudioButton {
                    required property int modelData
                    variant: "chip"
                    active: card.controller.videoBitrate === modelData
                    accentColor: StudioTheme.accentVideo
                    text: qsTr("%1k").arg(modelData)
                    onClicked: card.controller.videoBitrate = modelData
                }
            }
        }

        StudioSlider {
            Layout.fillWidth: true
            from: 500
            to: 8000
            stepSize: 100
            value: card.controller.videoBitrate
            accentColor: StudioTheme.accentVideo
            onMoved: card.controller.videoBitrate = Math.round(value)
        }
    }
}
