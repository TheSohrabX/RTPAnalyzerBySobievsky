import QtQuick
import QtQuick.Layouts
import QtGraphs
import App.Ui

StudioCard {
    id: chartsRoot
    required property var controller
    readonly property int maxWindowPoints: 60
    property int activeTab: 0 // 0 = Timing (Occupancy & Jitter), 1 = Throughput (kbps)
    property var timingPeaks: []
    property var ratePeaks: []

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

    function arrayMax(values) {
        let peak = 0
        for (let i = 0; i < values.length; ++i) {
            if (values[i] > peak) peak = values[i]
        }
        return peak
    }

    function niceAxisCeiling(rawPeak, minCeiling) {
        const padded = Math.max(minCeiling, rawPeak * 1.25)
        const steps = [10, 20, 25, 50, 100, 125, 200, 250, 500, 1000, 2000, 5000]
        const targetStep = padded / 4.0
        let chosen = steps[steps.length - 1]
        for (let i = 0; i < steps.length; ++i) {
            if (steps[i] >= targetStep) {
                chosen = steps[i]
                break
            }
        }
        return Math.max(minCeiling, Math.ceil(padded / chosen) * chosen)
    }

    function refreshTimingScale() {
        const visiblePeak = Math.max(arrayMax(chartsRoot.timingPeaks), chartsRoot.controller.jitterBufferMs)
        const nextMax = niceAxisCeiling(visiblePeak, 60)
        timingAxisY.max = nextMax
        timingAxisY.tickInterval = Math.max(10, nextMax / 4)
    }

    function refreshRateScale() {
        const visiblePeak = arrayMax(chartsRoot.ratePeaks)
        const nextMax = niceAxisCeiling(visiblePeak, 500)
        rateAxisY.max = nextMax
        rateAxisY.tickInterval = Math.max(100, nextMax / 4)
    }

    function clearCharts() {
        jitterSeries.clear()
        occupancySeries.clear()
        throughputSeries.clear()
        videoRateSeries.clear()
        audioRateSeries.clear()
        chartsRoot.timingPeaks = []
        chartsRoot.ratePeaks = []
        timingAxisX.min = 0
        timingAxisX.max = chartsRoot.maxWindowPoints
        rateAxisX.min = 0
        rateAxisX.max = chartsRoot.maxWindowPoints
        chartsRoot.refreshTimingScale()
        chartsRoot.refreshRateScale()
    }

    Connections {
        target: chartsRoot.controller

        function onListeningStateChanged() {
            if (chartsRoot.controller.isListening) {
                chartsRoot.clearCharts()
            }
        }

        function onJitterBufferMsChanged() {
            chartsRoot.refreshTimingScale()
        }

        function onTelemetrySampleAppended(tick, jitterMs, occupancyMs, throughputKbps, lossPct) {
            const videoKbps = chartsRoot.controller.videoBitrateKbps
            const audioKbps = chartsRoot.controller.audioBitrateKbps

            jitterSeries.append(tick, jitterMs)
            occupancySeries.append(tick, occupancyMs)
            throughputSeries.append(tick, throughputKbps)
            videoRateSeries.append(tick, videoKbps)
            audioRateSeries.append(tick, audioKbps)

            chartsRoot.timingPeaks.push(Math.max(jitterMs, occupancyMs))
            chartsRoot.ratePeaks.push(Math.max(throughputKbps, videoKbps, audioKbps))

            if (jitterSeries.count > chartsRoot.maxWindowPoints) {
                jitterSeries.remove(0)
                occupancySeries.remove(0)
                throughputSeries.remove(0)
                videoRateSeries.remove(0)
                audioRateSeries.remove(0)
                chartsRoot.timingPeaks.shift()
                chartsRoot.ratePeaks.shift()
            }

            const minX = Math.max(0, tick - chartsRoot.maxWindowPoints)
            const maxX = Math.max(chartsRoot.maxWindowPoints, tick)
            timingAxisX.min = minX
            timingAxisX.max = maxX
            rateAxisX.min = minX
            rateAxisX.max = maxX

            chartsRoot.refreshTimingScale()
            chartsRoot.refreshRateScale()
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
            Text { text: qsTr("Total (kbps)"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
        }

        RowLayout {
            visible: chartsRoot.activeTab === 1
            spacing: 5
            Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 3; radius: 2; color: StudioTheme.accentVideo }
            Text { text: qsTr("Video (kbps)"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
        }

        RowLayout {
            visible: chartsRoot.activeTab === 1
            spacing: 5
            Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 3; radius: 2; color: StudioTheme.accentAudio }
            Text { text: qsTr("Audio (kbps)"); color: StudioTheme.textSecondary; font.pixelSize: 10 }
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
            axisY: ValueAxis { id: timingAxisY; min: 0; max: 200; tickInterval: 50; subTickCount: 0 }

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
            axisY: ValueAxis { id: rateAxisY; min: 0; max: 3000; tickInterval: 750; subTickCount: 0 }

            LineSeries {
                id: throughputSeries
                name: qsTr("Total")
                color: StudioTheme.success
                width: 2.2
            }

            LineSeries {
                id: videoRateSeries
                name: qsTr("Video")
                color: StudioTheme.accentVideo
                width: 1.8
            }

            LineSeries {
                id: audioRateSeries
                name: qsTr("Audio")
                color: StudioTheme.accentAudio
                width: 1.8
            }
        }
    }
}
