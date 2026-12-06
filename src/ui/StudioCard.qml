import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card
    property string title: ""
    property string subtitle: ""
    property color accentColor: StudioTheme.accentVideo
    property bool expandBody: false
    default property alias content: bodyLayout.data
    property alias headerExtra: headerExtraRow.data

    implicitHeight: outerLayout.implicitHeight + (StudioTheme.padCard * 2)
    radius: StudioTheme.radiusCard
    color: StudioTheme.surface
    border.color: StudioTheme.border
    border.width: 1

    ColumnLayout {
        id: outerLayout
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: card.expandBody ? parent.bottom : undefined
        anchors.margins: StudioTheme.padCard
        spacing: 10

        RowLayout {
            visible: card.title.length > 0
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 3
                Layout.preferredHeight: 15
                radius: 2
                color: card.accentColor
            }

            Text {
                text: card.title
                color: StudioTheme.textPrimary
                font.pixelSize: StudioTheme.fontHeading
                font.weight: Font.DemiBold
            }

            Text {
                visible: card.subtitle.length > 0
                text: card.subtitle
                color: StudioTheme.textMuted
                font.pixelSize: StudioTheme.fontCaption
                Layout.fillWidth: true
                elide: Text.ElideRight
            }

            RowLayout {
                id: headerExtraRow
                visible: children.length > 0
                spacing: 6
            }
        }

        ColumnLayout {
            id: bodyLayout
            Layout.fillWidth: true
            Layout.fillHeight: card.expandBody
            spacing: 8
        }
    }
}
