import QtQuick
import QtQuick.Controls.Basic

Button {
    id: control
    property string variant: "secondary" // primary | danger | warning | secondary | chip | ghost
    property bool active: false
    property color accentColor: StudioTheme.accentVideo

    implicitHeight: variant === "chip" ? 30 : 34
    implicitWidth: Math.max(contentText.implicitWidth + 24, variant === "chip" ? 56 : 78)
    leftPadding: 12
    rightPadding: 12
    topPadding: 0
    bottomPadding: 0
    hoverEnabled: true

    background: Rectangle {
        radius: control.variant === "chip" ? 6 : StudioTheme.radiusControl
        color: {
            if (!control.enabled) return StudioTheme.surfaceInset
            if (control.variant === "primary") {
                return control.down ? Qt.darker(control.accentColor, 1.18)
                                    : (control.hovered ? Qt.lighter(control.accentColor, 1.1) : control.accentColor)
            }
            if (control.variant === "danger") {
                return control.down ? "#dc2626" : (control.hovered ? "#f87171" : "#ef4444")
            }
            if (control.variant === "warning") {
                return control.active ? StudioTheme.warningSoft
                                      : (control.hovered ? StudioTheme.surfaceElevated : StudioTheme.surfaceInset)
            }
            if (control.variant === "chip" && control.active) {
                return control.accentColor
            }
            if (control.variant === "ghost") {
                return control.hovered ? StudioTheme.surfaceElevated : "transparent"
            }
            return control.down ? StudioTheme.surfaceInset
                                : (control.hovered ? "#253145" : StudioTheme.surfaceElevated)
        }
        border.width: control.activeFocus ? 2 : 1
        border.color: {
            if (control.activeFocus) return StudioTheme.borderFocus
            if (!control.enabled) return StudioTheme.border
            if (control.variant === "primary" || control.variant === "danger") return "transparent"
            if (control.variant === "warning" && control.active) return StudioTheme.warning
            if (control.variant === "chip" && control.active) return control.accentColor
            return control.hovered ? StudioTheme.borderHover : StudioTheme.border
        }

        Behavior on color { ColorAnimation { duration: 110 } }
    }

    contentItem: Text {
        id: contentText
        text: control.text
        font.pixelSize: control.variant === "chip" ? 11 : StudioTheme.fontBody
        font.weight: (control.variant === "primary" || control.variant === "danger" || control.active)
                     ? Font.DemiBold : Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: {
            if (!control.enabled) return StudioTheme.textMuted
            if (control.variant === "primary" || (control.variant === "chip" && control.active)) {
                return StudioTheme.textOnAccent
            }
            if (control.variant === "danger") return "#ffffff"
            if (control.variant === "warning" && control.active) return StudioTheme.warning
            return StudioTheme.textPrimary
        }
    }
}
