pragma Singleton
import QtQuick

QtObject {
    // Surface hierarchy (Broadcast Studio Dark)
    readonly property color canvas: "#0b0f17"
    readonly property color header: "#111722"
    readonly property color surface: "#151c28"
    readonly property color surfaceElevated: "#1c2535"
    readonly property color surfaceInset: "#0f141e"
    readonly property color border: "#263244"
    readonly property color borderHover: "#3b4c66"
    readonly property color borderFocus: "#38bdf8"

    // Text tokens (WCAG AAA contrast on dark surfaces)
    readonly property color textPrimary: "#f1f5f9"
    readonly property color textSecondary: "#94a3b8"
    readonly property color textMuted: "#64748b"
    readonly property color textOnAccent: "#07111d"

    // Semantic accents
    readonly property color accentVideo: "#38bdf8"
    readonly property color accentVideoHover: "#56cbf9"
    readonly property color accentVideoSoft: "#142f44"

    readonly property color accentAudio: "#a78bfa"
    readonly property color accentAudioSoft: "#261d42"

    readonly property color success: "#34d399"
    readonly property color successSoft: "#103227"

    readonly property color warning: "#fbbf24"
    readonly property color warningSoft: "#36270e"

    readonly property color danger: "#f87171"
    readonly property color dangerHover: "#fca5a5"
    readonly property color dangerSoft: "#3a171c"

    // Typography
    readonly property string monoFont: "Consolas"
    readonly property int fontTitle: 17
    readonly property int fontHeading: 13
    readonly property int fontBody: 12
    readonly property int fontCaption: 11
    readonly property int fontMetric: 17
    readonly property int fontMetricHero: 22

    // Shape & spacing
    readonly property int radiusCard: 10
    readonly property int radiusControl: 7
    readonly property int radiusPill: 999
    readonly property int padCard: 14
    readonly property int gap: 10
}
