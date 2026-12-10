pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import App.Ui

StudioCard {
    id: card
    required property var controller
    signal browseRequested()

    title: qsTr("Audio Stream")
    subtitle: qsTr("Independent Stream • Port %1 • PT 98 (Opus) / PT 0 (PCMU)").arg(card.controller.audioPort)
    accentColor: StudioTheme.accentAudio

    RowLayout {
        Layout.fillWidth: true
        spacing: 10

        StudioSegmentedBar {
            Layout.fillWidth: true
            model: [qsTr("Live Microphone"), qsTr("Pre-recorded Audio File (Loop)")]
            currentIndex: card.controller.audioSourceType
            interactive: !card.controller.isStreaming
            accentColor: StudioTheme.accentAudio
            onSelected: (idx) => card.controller.audioSourceType = idx
        }

        StudioStatusPill {
            visible: card.controller.audioSourceType === 1
            text: card.controller.audioFileExists ? qsTr("File Ready") : qsTr("No File")
            dotColor: card.controller.audioFileExists ? StudioTheme.success : StudioTheme.danger
            bgColor: card.controller.audioFileExists ? StudioTheme.successSoft : StudioTheme.dangerSoft
            textColor: card.controller.audioFileExists ? StudioTheme.success : StudioTheme.danger
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: card.controller.audioSourceType === 1
        spacing: 8

        StudioTextField {
            Layout.fillWidth: true
            placeholderText: qsTr("Select an audio file (.wav, .mp3, .ogg) or click Sample")
            text: card.controller.audioFilePath
            enabled: !card.controller.isStreaming
            onTextEdited: card.controller.audioFilePath = text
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
                model: ["Opus", "PCMU"]
                currentIndex: card.controller.audioCodec === "PCMU" ? 1 : 0
                accentColor: StudioTheme.accentAudio
                onSelected: (idx) => card.controller.audioCodec = (idx === 1) ? "PCMU" : "Opus"
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4
            Text { text: qsTr("Quality Profile"); color: StudioTheme.textSecondary; font.pixelSize: StudioTheme.fontCaption }
            StudioSegmentedBar {
                Layout.fillWidth: true
                model: [qsTr("Music Hi-Fi"), qsTr("Voice")]
                currentIndex: card.controller.audioQuality === "Voice" ? 1 : 0
                interactive: card.controller.audioCodec === "Opus"
                accentColor: StudioTheme.accentAudio
                onSelected: (idx) => card.controller.audioQuality = (idx === 1) ? "Voice" : "Music"
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4
            Text {
                text: card.controller.audioCodec === "PCMU"
                      ? qsTr("Bitrate: 64 kbps (Fixed)")
                      : qsTr("Bitrate: %1 kbps").arg(card.controller.audioBitrate)
                color: StudioTheme.textSecondary
                font.pixelSize: StudioTheme.fontCaption
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                enabled: card.controller.audioCodec === "Opus"
                Repeater {
                    model: [32, 64, 128]
                    StudioButton {
                        required property int modelData
                        Layout.fillWidth: true
                        variant: "chip"
                        active: card.controller.audioBitrate === modelData && card.controller.audioCodec === "Opus"
                        accentColor: StudioTheme.accentAudio
                        text: qsTr("%1k").arg(modelData)
                        onClicked: card.controller.audioBitrate = modelData
                    }
                }
            }
        }
    }

    Text {
        visible: card.controller.audioCodec === "PCMU"
        Layout.fillWidth: true
        text: qsTr("PCMU (ITU-T G.711 μ-law, PT 0) uses fixed 8 kHz mono 8-bit sampling (64 kbps) with no bitrate or quality profile options.")
        color: StudioTheme.textMuted
        font.pixelSize: 10
        wrapMode: Text.WordWrap
    }
}
