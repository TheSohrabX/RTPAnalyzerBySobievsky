import QtQuick
import QtQuick.Controls.Basic

TextField {
    id: field
    implicitHeight: 34
    leftPadding: 10
    rightPadding: 10
    color: enabled ? StudioTheme.textPrimary : StudioTheme.textMuted
    placeholderTextColor: StudioTheme.textMuted
    selectionColor: StudioTheme.accentVideoSoft
    selectedTextColor: StudioTheme.textPrimary
    font.pixelSize: StudioTheme.fontBody
    verticalAlignment: Text.AlignVCenter

    background: Rectangle {
        radius: StudioTheme.radiusControl
        color: field.enabled ? StudioTheme.surfaceInset : "#0d121b"
        border.width: field.activeFocus ? 2 : 1
        border.color: field.activeFocus ? StudioTheme.borderFocus
                                        : (field.hovered ? StudioTheme.borderHover : StudioTheme.border)
    }
}
