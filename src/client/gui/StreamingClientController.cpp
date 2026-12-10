#include "StreamingClientController.h"

#include <QDateTime>
#include <QPointer>
#include <QThread>

#include "ClientConfig.h"
#include "ClientDaemon.h"

namespace app::gui {

namespace {

constexpr qsizetype kMaxEventLogEntries = 80;

/// Sanitizes an experiment tag into a safe client CSV filename.
auto makeClientCsvPath(const QString& scenarioTag) -> QString {
    QString clean = scenarioTag.trimmed();

    if (clean.isEmpty()) {
        clean = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    }

    clean.replace(' ', '_');
    return QStringLiteral("experiments/client_") + clean + QStringLiteral(".csv");
}

} // namespace

/// Private implementation encapsulating client daemon worker thread and state.
class StreamingClientController::Impl {
public:
    /// Launches worker thread and connects daemon signals to GUI thread.
    explicit Impl(StreamingClientController* parent) : m_parent{parent} {
        m_daemon = new app::client::ClientDaemon();
        m_daemon->moveToThread(&m_workerThread);
        QObject::connect(&m_workerThread, &QThread::finished, m_daemon, &QObject::deleteLater);

        QObject::connect(m_daemon, &app::client::ClientDaemon::listeningStateChanged, m_parent, [this](bool active) {
            m_isListening = active;

            if (active) {
                m_sampleTick = 0;

                if (!m_lastError.isEmpty()) {
                    m_lastError.clear();
                    emit m_parent->lastErrorChanged();
                }
            }

            emit m_parent->listeningStateChanged();
        });

        QObject::connect(m_daemon, &app::client::ClientDaemon::errorOccurred, m_parent,
                         [this](const QString& message) {
                             m_lastError = message;
                             emit m_parent->lastErrorChanged();
                         });

        QObject::connect(m_daemon, &app::client::ClientDaemon::csvRecordingStateChanged, m_parent,
                         [this](bool active) {
                             m_isCsvRecording = active;
                             emit m_parent->csvRecordingStateChanged();
                         });

        QObject::connect(m_daemon, &app::client::ClientDaemon::videoFrameReady, m_parent,
                         [this](const QVideoFrame& frame) {
                             if (m_videoSink) {
                                 m_videoSink->setVideoFrame(frame);
                             }
                         });

        QObject::connect(m_daemon, &app::client::ClientDaemon::telemetryUpdated, m_parent,
                         [this](const app::client::ClientTelemetry& t) {
                             m_telemetry = t;
                             ++m_sampleTick;
                             emit m_parent->telemetryUpdated();
                             emit m_parent->telemetrySampleAppended(m_sampleTick, t.videoJitterMs, t.bufferOccupancyMs,
                                                                    t.totalThroughputKbps, t.videoPacketLossPercent);
                         });

        QObject::connect(m_daemon, &app::client::ClientDaemon::eventLogged, m_parent, [this](const QString& entry) {
            m_eventLog.prepend(entry);

            while (m_eventLog.size() > kMaxEventLogEntries) {
                m_eventLog.removeLast();
            }

            emit m_parent->eventLogChanged();
        });

        m_workerThread.start();
    }

    /// Stops daemon synchronously and joins worker thread.
    ~Impl() {
        if (m_daemon) {
            QMetaObject::invokeMethod(m_daemon, "stop", Qt::BlockingQueuedConnection);
        }

        m_workerThread.quit();
        m_workerThread.wait();
    }

    /// Enters global busy overlay state with descriptive status message.
    void beginBusy(QString message) {
        m_isBusy = true;
        m_busyMessage = std::move(message);
        emit m_parent->busyStateChanged();
    }

    /// Leaves global busy overlay state cleanly.
    void endBusy() {
        if (!m_isBusy) {
            return;
        }

        m_isBusy = false;
        m_busyMessage.clear();
        emit m_parent->busyStateChanged();
    }

    /// Starts listening asynchronously on worker thread.
    void startListening() {
        if (m_isBusy) {
            return;
        }

        beginBusy(QStringLiteral("Binding RTP/RTCP sockets, jitter buffers & decoders..."));

        const app::client::ClientConfig cfg{
            .serverHost = m_serverHost.trimmed(),
            .videoPort = static_cast<quint16>(m_videoPort),
            .videoRtcpPort = static_cast<quint16>(m_videoPort + 1),
            .audioPort = static_cast<quint16>(m_audioPort),
            .audioRtcpPort = static_cast<quint16>(m_audioPort + 1),
            .jitterBufferMs = static_cast<uint32_t>(m_jitterBufferMs),
            .flushOnCodecSwitch = m_flushOnCodecSwitch,
            .enableAudioPlayback = true
        };

        QPointer<StreamingClientController> guard{m_parent};
        const float initialVol = static_cast<float>(m_audioVolume);
        const bool initialMuted = m_audioMuted;

        QMetaObject::invokeMethod(
            m_daemon,
            [daemon = m_daemon, cfg, initialVol, initialMuted, guard, this]() {
                if (daemon->start(cfg)) {
                    daemon->setAudioVolume(initialVol);
                    daemon->setAudioMuted(initialMuted);
                }

                if (guard) {
                    QMetaObject::invokeMethod(guard, [this]() { endBusy(); }, Qt::QueuedConnection);
                }
            },
            Qt::QueuedConnection);
    }

    /// Stops listening asynchronously on worker thread.
    void stopListening() {
        if (m_isBusy) {
            return;
        }

        beginBusy(QStringLiteral("Closing RTP/RTCP sockets & releasing decoders..."));
        QPointer<StreamingClientController> guard{m_parent};

        QMetaObject::invokeMethod(
            m_daemon,
            [daemon = m_daemon, guard, this]() {
                daemon->stop();

                if (guard) {
                    QMetaObject::invokeMethod(guard, [this]() { endBusy(); }, Qt::QueuedConnection);
                }
            },
            Qt::QueuedConnection);
    }

    /// Resizes jitter buffer live on worker thread.
    void updateJitterBufferMs(int ms) {
        m_jitterBufferMs = ms;

        QMetaObject::invokeMethod(
            m_daemon, [daemon = m_daemon, ms]() { daemon->setJitterBufferMs(static_cast<uint32_t>(ms)); },
            Qt::QueuedConnection);
    }

    /// Updates codec-switch flush policy live on worker thread.
    void updateFlushOnCodecSwitch(bool enabled) {
        m_flushOnCodecSwitch = enabled;

        QMetaObject::invokeMethod(
            m_daemon, [daemon = m_daemon, enabled]() { daemon->setFlushOnCodecSwitch(enabled); },
            Qt::QueuedConnection);
    }

    /// Updates audio playback volume live on worker thread.
    void updateAudioVolume(double volume) {
        m_audioVolume = volume;

        QMetaObject::invokeMethod(
            m_daemon, [daemon = m_daemon, volume]() { daemon->setAudioVolume(static_cast<float>(volume)); },
            Qt::QueuedConnection);
    }

    /// Updates audio mute state live on worker thread.
    void updateAudioMuted(bool muted) {
        m_audioMuted = muted;

        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, muted]() { daemon->setAudioMuted(muted); },
                                  Qt::QueuedConnection);
    }

    /// Starts CSV logging asynchronously on worker thread.
    void startCsvRecording(const QString& tag) {
        const QString path = makeClientCsvPath(tag);
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, path]() { daemon->startCsvRecording(path); },
                                  Qt::QueuedConnection);
    }

    /// Stops CSV logging asynchronously on worker thread.
    void stopCsvRecording() {
        QMetaObject::invokeMethod(m_daemon, "stopCsvRecording", Qt::QueuedConnection);
    }

    StreamingClientController* m_parent{nullptr};
    QThread m_workerThread{};
    app::client::ClientDaemon* m_daemon{nullptr};
    QPointer<QVideoSink> m_videoSink{};

    bool m_isListening{false};
    bool m_isBusy{false};
    QString m_busyMessage{};
    QString m_lastError{};
    bool m_isCsvRecording{false};
    QString m_serverHost{"127.0.0.1"};
    int m_videoPort{5004};
    int m_audioPort{5006};
    int m_jitterBufferMs{100};
    bool m_flushOnCodecSwitch{true};
    double m_audioVolume{1.0};
    bool m_audioMuted{false};
    int m_sampleTick{0};
    app::client::ClientTelemetry m_telemetry{};
    QStringList m_eventLog{};
};

/// Constructs client GUI controller and launches worker thread.
StreamingClientController::StreamingClientController(QObject* parent)
    : QObject{parent}, m_impl{std::make_unique<Impl>(this)} {
}

/// Destructor stops worker thread cleanly.
StreamingClientController::~StreamingClientController() = default;

/// Returns true when actively receiving RTP streams.
auto StreamingClientController::isListening() const noexcept -> bool {
    return m_impl->m_isListening;
}

/// Returns true while client sockets and decoders are starting or stopping.
auto StreamingClientController::isBusy() const noexcept -> bool {
    return m_impl->m_isBusy;
}

/// Returns status label displayed on the global loading overlay.
auto StreamingClientController::busyMessage() const noexcept -> QString {
    return m_impl->m_busyMessage;
}

/// Returns most recent validation or socket binding error message.
auto StreamingClientController::lastError() const noexcept -> QString {
    return m_impl->m_lastError;
}

/// Returns true when CSV metrics logging is active.
auto StreamingClientController::isCsvRecording() const noexcept -> bool {
    return m_impl->m_isCsvRecording;
}

/// Returns bound QML VideoOutput video sink.
auto StreamingClientController::videoSink() const noexcept -> QVideoSink* {
    return m_impl->m_videoSink.data();
}

/// Binds QML VideoOutput video sink for live frame presentation.
void StreamingClientController::setVideoSink(QVideoSink* sink) {
    if (m_impl->m_videoSink.data() != sink) {
        m_impl->m_videoSink = sink;
        emit videoSinkChanged();
    }
}

/// Returns configured remote server IP filter ("0.0.0.0" or empty accepts any).
auto StreamingClientController::serverHost() const noexcept -> QString {
    return m_impl->m_serverHost;
}

/// Sets remote server IP filter for multi-device streaming.
void StreamingClientController::setServerHost(const QString& host) {
    if (m_impl->m_serverHost != host) {
        m_impl->m_serverHost = host;
        emit serverHostChanged();
    }
}

/// Returns video RTP listen port.
auto StreamingClientController::videoPort() const noexcept -> int {
    return m_impl->m_videoPort;
}

/// Sets video RTP listen port.
void StreamingClientController::setVideoPort(int port) {
    if (m_impl->m_videoPort != port) {
        m_impl->m_videoPort = port;
        emit videoPortChanged();
    }
}

/// Returns audio RTP listen port.
auto StreamingClientController::audioPort() const noexcept -> int {
    return m_impl->m_audioPort;
}

/// Sets audio RTP listen port.
void StreamingClientController::setAudioPort(int port) {
    if (m_impl->m_audioPort != port) {
        m_impl->m_audioPort = port;
        emit audioPortChanged();
    }
}

/// Returns configured jitter buffer target size in milliseconds.
auto StreamingClientController::jitterBufferMs() const noexcept -> int {
    return m_impl->m_jitterBufferMs;
}

/// Dynamically updates jitter buffer target size in milliseconds.
void StreamingClientController::setJitterBufferMs(int ms) {
    if (m_impl->m_jitterBufferMs != ms) {
        m_impl->updateJitterBufferMs(ms);
        emit jitterBufferMsChanged();
    }
}

/// Returns true if old-codec packets flush on payload-type switch.
auto StreamingClientController::flushOnCodecSwitch() const noexcept -> bool {
    return m_impl->m_flushOnCodecSwitch;
}

/// Configures whether old-codec packets flush on payload-type switch.
void StreamingClientController::setFlushOnCodecSwitch(bool enabled) {
    if (m_impl->m_flushOnCodecSwitch != enabled) {
        m_impl->updateFlushOnCodecSwitch(enabled);
        emit flushOnCodecSwitchChanged();
    }
}

/// Returns audio volume in [0.0, 1.0].
auto StreamingClientController::audioVolume() const noexcept -> double {
    return m_impl->m_audioVolume;
}

/// Sets audio playback volume in [0.0, 1.0].
void StreamingClientController::setAudioVolume(double volume) {
    if (m_impl->m_audioVolume != volume) {
        m_impl->updateAudioVolume(volume);
        emit audioVolumeChanged();
    }
}

/// Returns true when audio output is muted.
auto StreamingClientController::audioMuted() const noexcept -> bool {
    return m_impl->m_audioMuted;
}

/// Toggles audio output mute state.
void StreamingClientController::setAudioMuted(bool muted) {
    if (m_impl->m_audioMuted != muted) {
        m_impl->updateAudioMuted(muted);
        emit audioMutedChanged();
    }
}

/// Returns measured end-to-end latency in milliseconds.
auto StreamingClientController::endToEndLatencyMs() const noexcept -> double {
    return m_impl->m_telemetry.endToEndLatencyMs;
}

/// Returns video RTP packet loss percentage.
auto StreamingClientController::videoPacketLossPercent() const noexcept -> double {
    return m_impl->m_telemetry.videoPacketLossPercent;
}

/// Returns audio RTP packet loss percentage.
auto StreamingClientController::audioPacketLossPercent() const noexcept -> double {
    return m_impl->m_telemetry.audioPacketLossPercent;
}

/// Returns video RFC 3550 interarrival jitter in milliseconds.
auto StreamingClientController::videoJitterMs() const noexcept -> double {
    return m_impl->m_telemetry.videoJitterMs;
}

/// Returns audio RFC 3550 interarrival jitter in milliseconds.
auto StreamingClientController::audioJitterMs() const noexcept -> double {
    return m_impl->m_telemetry.audioJitterMs;
}

/// Returns measured received video bitrate in kbps.
auto StreamingClientController::videoBitrateKbps() const noexcept -> double {
    return m_impl->m_telemetry.videoThroughputKbps;
}

/// Returns measured received audio bitrate in kbps.
auto StreamingClientController::audioBitrateKbps() const noexcept -> double {
    return m_impl->m_telemetry.audioThroughputKbps;
}

/// Returns combined received throughput in kbps.
auto StreamingClientController::totalThroughputKbps() const noexcept -> double {
    return m_impl->m_telemetry.totalThroughputKbps;
}

/// Returns received video RTP packet rate in pkt/s.
auto StreamingClientController::videoPacketRatePps() const noexcept -> double {
    return m_impl->m_telemetry.videoPacketRatePps;
}

/// Returns received audio RTP packet rate in pkt/s.
auto StreamingClientController::audioPacketRatePps() const noexcept -> double {
    return m_impl->m_telemetry.audioPacketRatePps;
}

/// Returns current jitter buffer occupancy in milliseconds.
auto StreamingClientController::bufferOccupancyMs() const noexcept -> double {
    return m_impl->m_telemetry.bufferOccupancyMs;
}

/// Returns current jitter buffer fill percentage relative to target depth.
auto StreamingClientController::bufferOccupancyPercent() const noexcept -> double {
    return m_impl->m_telemetry.bufferOccupancyPercent;
}

/// Returns current number of packets queued in video jitter buffer.
auto StreamingClientController::bufferQueuedPackets() const noexcept -> quint64 {
    return m_impl->m_telemetry.bufferQueuedPackets;
}

/// Returns cumulative video jitter buffer underflow (stall) count.
auto StreamingClientController::bufferUnderflowCount() const noexcept -> quint64 {
    return m_impl->m_telemetry.bufferUnderflowCount;
}

/// Returns cumulative late-arrival packet drops.
auto StreamingClientController::bufferLateDropCount() const noexcept -> quint64 {
    return m_impl->m_telemetry.bufferLateDropCount;
}

/// Returns cumulative out-of-order packets restored by jitter buffer.
auto StreamingClientController::bufferReorderedCount() const noexcept -> quint64 {
    return m_impl->m_telemetry.bufferReorderedCount;
}

/// Returns cumulative old packets flushed during codec switches.
auto StreamingClientController::bufferFlushedCount() const noexcept -> quint64 {
    return m_impl->m_telemetry.bufferFlushedCount;
}

/// Returns actual rendered video frame rate in FPS.
auto StreamingClientController::renderedVideoFps() const noexcept -> double {
    return m_impl->m_telemetry.renderedVideoFps;
}

/// Returns active decoded video frame width.
auto StreamingClientController::videoWidth() const noexcept -> int {
    return static_cast<int>(m_impl->m_telemetry.videoWidth);
}

/// Returns active decoded video frame height.
auto StreamingClientController::videoHeight() const noexcept -> int {
    return static_cast<int>(m_impl->m_telemetry.videoHeight);
}

/// Returns active detected video codec name.
auto StreamingClientController::activeVideoCodec() const noexcept -> QString {
    return m_impl->m_telemetry.activeVideoCodec;
}

/// Returns active detected video RTP payload type.
auto StreamingClientController::activeVideoPt() const noexcept -> int {
    return static_cast<int>(m_impl->m_telemetry.activeVideoPt);
}

/// Returns active detected audio codec name.
auto StreamingClientController::activeAudioCodec() const noexcept -> QString {
    return m_impl->m_telemetry.activeAudioCodec;
}

/// Returns active detected audio RTP payload type.
auto StreamingClientController::activeAudioPt() const noexcept -> int {
    return static_cast<int>(m_impl->m_telemetry.activeAudioPt);
}

/// Returns client process CPU utilization percentage.
auto StreamingClientController::clientCpuPercent() const noexcept -> double {
    return m_impl->m_telemetry.clientCpuPercent;
}

/// Returns normalized audio output peak level [0.0, 1.0].
auto StreamingClientController::audioPeakLevel() const noexcept -> double {
    return static_cast<double>(m_impl->m_telemetry.audioPeakLevel);
}

/// Returns cumulative received video RTP packets.
auto StreamingClientController::totalVideoPackets() const noexcept -> quint64 {
    return m_impl->m_telemetry.totalVideoPackets;
}

/// Returns cumulative received audio RTP packets.
auto StreamingClientController::totalAudioPackets() const noexcept -> quint64 {
    return m_impl->m_telemetry.totalAudioPackets;
}

/// Returns cumulative RTCP Sender Reports received.
auto StreamingClientController::rtcpSrReceived() const noexcept -> quint64 {
    return m_impl->m_telemetry.rtcpSrReceived;
}

/// Returns cumulative RTCP Receiver Reports transmitted.
auto StreamingClientController::rtcpRrSent() const noexcept -> quint64 {
    return m_impl->m_telemetry.rtcpRrSent;
}

/// Returns recent timestamped stream transition events.
auto StreamingClientController::eventLog() const noexcept -> QStringList {
    return m_impl->m_eventLog;
}

/// Starts RTP/RTCP client reception using configured ports and buffer settings.
void StreamingClientController::startListening() {
    m_impl->startListening();
}

/// Stops RTP/RTCP client reception.
void StreamingClientController::stopListening() {
    m_impl->stopListening();
}

/// Starts 1-Hz CSV telemetry logging with scenario tag.
void StreamingClientController::startCsvRecording(const QString& scenarioTag) {
    m_impl->startCsvRecording(scenarioTag);
}

/// Stops CSV telemetry logging.
void StreamingClientController::stopCsvRecording() {
    m_impl->stopCsvRecording();
}

/// Clears diagnostic event log list.
void StreamingClientController::clearEventLog() {
    m_impl->m_eventLog.clear();
    emit eventLogChanged();
}

/// Clears current UI error banner message.
void StreamingClientController::clearError() {
    if (!m_impl->m_lastError.isEmpty()) {
        m_impl->m_lastError.clear();
        emit lastErrorChanged();
    }
}

} // namespace app::gui
