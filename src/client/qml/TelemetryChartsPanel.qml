import QtQuick
import QtQuick.Layouts
import QtGraphs
import App.Ui

StudioCard {
    id: chartsRoot
    required property var controller
    readonly property int maxWindowPoints: 60
    property int activeTab: 0 // 0 = Timing (Occupancy & Jitter), 1 = Throughput (kbps)

    expandBody: true
    title: qsTr("Live Telemetry")
    subtitle: qsTr("60s window")
    accentColor: StudioTheme.success

    headerExtra: StudioSegmentedBar {
        Layout.preferredWidth: 210
        implicitHeight: 24
        model: [qsTr("Timing (ms)"), qsTr("Throughput")]
        currentIndex: chartsRoot.activeTab
        accentColor: chartsRoot.activeTab === 0 ? StudioTheme.accentVideo : StudioTheme.success
        onSelected: (idx) => chartsRoot.activeTab = idx
    }

    function clearCharts() {
        jitterSeries.clear()
        occupancySeries.clear()
        throughputSeries.clear()
        timingAxisX.min = 0
        timingAxisX.max = chartsRoot.maxWindowPoints
        rateAxisX.min = 0
        rateAxisX.max = chartsRoot.maxWindowPoints
    }

    Connections {
        target: chartsRoot.controller

        function onListeningStateChanged() {
            if (chartsRoot.controller.isListening) {
                chartsRoot.clearCharts()
            }
        }

        function onTelemetrySampleAppended(tick, jitterMs, occupancyMs, throughputKbps, lossPct) {
            jitterSeries.append(tick, jitterMs)
            occupancySeries.append(tick, occupancyMs)
            throughputSeries.append(tick, throughputKbps)

            if (jitterSeries.count > chartsRoot.maxWindowPoints) {
                jitterSeries.remove(0)
                occupancySeries.remove(0)
                throughputSeries.remove(0)
            }

            const minX = Math.max(0, tick - chartsRoot.maxWindowPoints)
            const maxX = Math.max(chartsRoot.maxWindowPoints, tick)
            timingAxisX.min = minX
            timingAxisX.max = maxX
            rateAxisX.min = minX
            rateAxisX.max = maxX

            const peakTiming = Math.max(jitterMs, occupancyMs, chartsRoot.controller.jitterBufferMs * 1.15)
            timingAxisY.max = Math.max(50, Math.ceil(peakTiming / 50) * 50)
            rateAxisY.max = Math.max(1000, Math.ceil((throughputKbps * 1.25) / 500) * 500)
        }
    }

    // Legend Row
    RowLayout {
        Layout.fillWidth: true
        spacing: 14

        RowLayout {
            visible: chartsRoot.activeTab === 0
            spacing: 5
            Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 3; radius: 2; color: StudioTheme.accentVideo }
            Text { text: qsTr("Buffer Occupancy (ms)"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
        }

        RowLayout {
            visible: chartsRoot.activeTab === 0
            spacing: 5
            Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 3; radius: 2; color: StudioTheme.warning }
            Text { text: qsTr("Interarrival Jitter (ms)"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
        }

        RowLayout {
            visible: chartsRoot.activeTab === 1
            spacing: 5
            Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 3; radius: 2; color: StudioTheme.success }
            Text { text: qsTr("Received Throughput (kbps)"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
        }

        Item { Layout.fillWidth: true }
    }

    // Plot Area
    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 110
        radius: 7
        color: StudioTheme.surfaceInset
        border.color: StudioTheme.border
        clip: true

        GraphsView {
            anchors.fill: parent
            anchors.margins: 2
            marginTop: 6
            marginBottom: 4
            marginLeft: 2
            marginRight: 8
            visible: chartsRoot.activeTab === 0
            theme: GraphsTheme {
                theme: GraphsTheme.Theme.UserDefined
                backgroundColor: "#0f141e"
                plotAreaBackgroundColor: "#0f141e"
                grid.mainColor: "#1e293b"
                grid.subColor: "#151d2b"
                axisX.mainColor: "#334155"
                axisY.mainColor: "#334155"
                axisX.labelTextColor: "#94a3b8"
                axisY.labelTextColor: "#94a3b8"
            }

            axisX: ValueAxis { id: timingAxisX; min: 0; max: 60; tickInterval: 15; subTickCount: 0 }
            axisY: ValueAxis { id: timingAxisY; min: 0; max: 200; tickInterval: Math.max(50, Math.round(max / 4)); subTickCount: 0 }

            LineSeries {
                id: occupancySeries
                name: qsTr("Occupancy")
                color: StudioTheme.accentVideo
                width: 2.2
            }

            LineSeries {
                id: jitterSeries
                name: qsTr("Jitter")
                color: StudioTheme.warning
                width: 2.2
            }
        }

        GraphsView {
            anchors.fill: parent
            anchors.margins: 2
            marginTop: 6
            marginBottom: 4
            marginLeft: 2
            marginRight: 8
            visible: chartsRoot.activeTab === 1
            theme: GraphsTheme {
                theme: GraphsTheme.Theme.UserDefined
                backgroundColor: "#0f141e"
                plotAreaBackgroundColor: "#0f141e"
                grid.mainColor: "#1e293b"
                grid.subColor: "#151d2b"
                axisX.mainColor: "#334155"
                axisY.mainColor: "#334155"
                axisX.labelTextColor: "#94a3b8"
                axisY.labelTextColor: "#94a3b8"
            }

            axisX: ValueAxis { id: rateAxisX; min: 0; max: 60; tickInterval: 15; subTickCount: 0 }
            axisY: ValueAxis { id: rateAxisY; min: 0; max: 3000; tickInterval: Math.max(500, Math.round(max / 4)); subTickCount: 0 }

            LineSeries {
                id: throughputSeries
                name: qsTr("Throughput")
                color: StudioTheme.success
                width: 2.2
            }
        }
    }
}
