#pragma once

#include <memory>

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVideoSink>
#include <QtQml/qqmlregistration.h>

namespace app::gui {

/// Thin QML bridge controller exposing client RTP reception, buffer controls, and metrics.
class StreamingClientController : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // clang-format off
    Q_PROPERTY(bool isListening READ isListening NOTIFY listeningStateChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyStateChanged)
    Q_PROPERTY(QString busyMessage READ busyMessage NOTIFY busyStateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(bool isCsvRecording READ isCsvRecording NOTIFY csvRecordingStateChanged)
    Q_PROPERTY(QVideoSink* videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
    Q_PROPERTY(QString serverHost READ serverHost WRITE setServerHost NOTIFY serverHostChanged)
    Q_PROPERTY(int videoPort READ videoPort WRITE setVideoPort NOTIFY videoPortChanged)
    Q_PROPERTY(int audioPort READ audioPort WRITE setAudioPort NOTIFY audioPortChanged)
    Q_PROPERTY(int jitterBufferMs READ jitterBufferMs WRITE setJitterBufferMs NOTIFY jitterBufferMsChanged)
    Q_PROPERTY(bool flushOnCodecSwitch READ flushOnCodecSwitch WRITE setFlushOnCodecSwitch NOTIFY flushOnCodecSwitchChanged)
    Q_PROPERTY(double audioVolume READ audioVolume WRITE setAudioVolume NOTIFY audioVolumeChanged)
    Q_PROPERTY(bool audioMuted READ audioMuted WRITE setAudioMuted NOTIFY audioMutedChanged)
    Q_PROPERTY(double endToEndLatencyMs READ endToEndLatencyMs NOTIFY telemetryUpdated)
    Q_PROPERTY(double videoPacketLossPercent READ videoPacketLossPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioPacketLossPercent READ audioPacketLossPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(double videoJitterMs READ videoJitterMs NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioJitterMs READ audioJitterMs NOTIFY telemetryUpdated)
    Q_PROPERTY(double videoBitrateKbps READ videoBitrateKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioBitrateKbps READ audioBitrateKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(double totalThroughputKbps READ totalThroughputKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(double videoPacketRatePps READ videoPacketRatePps NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioPacketRatePps READ audioPacketRatePps NOTIFY telemetryUpdated)
    Q_PROPERTY(double bufferOccupancyMs READ bufferOccupancyMs NOTIFY telemetryUpdated)
    Q_PROPERTY(double bufferOccupancyPercent READ bufferOccupancyPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 bufferQueuedPackets READ bufferQueuedPackets NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 bufferUnderflowCount READ bufferUnderflowCount NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 bufferLateDropCount READ bufferLateDropCount NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 bufferReorderedCount READ bufferReorderedCount NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 bufferFlushedCount READ bufferFlushedCount NOTIFY telemetryUpdated)
    Q_PROPERTY(double renderedVideoFps READ renderedVideoFps NOTIFY telemetryUpdated)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY telemetryUpdated)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY telemetryUpdated)
    Q_PROPERTY(QString activeVideoCodec READ activeVideoCodec NOTIFY telemetryUpdated)
    Q_PROPERTY(int activeVideoPt READ activeVideoPt NOTIFY telemetryUpdated)
    Q_PROPERTY(QString activeAudioCodec READ activeAudioCodec NOTIFY telemetryUpdated)
    Q_PROPERTY(int activeAudioPt READ activeAudioPt NOTIFY telemetryUpdated)
    Q_PROPERTY(double clientCpuPercent READ clientCpuPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioPeakLevel READ audioPeakLevel NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 totalVideoPackets READ totalVideoPackets NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 totalAudioPackets READ totalAudioPackets NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 rtcpSrReceived READ rtcpSrReceived NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 rtcpRrSent READ rtcpRrSent NOTIFY telemetryUpdated)
    Q_PROPERTY(QStringList eventLog READ eventLog NOTIFY eventLogChanged)
    // clang-format on

public:
    /// Constructs client GUI controller and launches worker thread.
    explicit StreamingClientController(QObject* parent = nullptr);

    /// Destructor stops worker thread cleanly.
    ~StreamingClientController() override;

    /// Returns true when actively receiving RTP streams.
    [[nodiscard]] auto isListening() const noexcept -> bool;

    /// Returns true while client sockets and decoders are starting or stopping.
    [[nodiscard]] auto isBusy() const noexcept -> bool;

    /// Returns status label displayed on the global loading overlay.
    [[nodiscard]] auto busyMessage() const noexcept -> QString;

    /// Returns most recent validation or socket binding error message.
    [[nodiscard]] auto lastError() const noexcept -> QString;

    /// Returns true when CSV metrics logging is active.
    [[nodiscard]] auto isCsvRecording() const noexcept -> bool;

    /// Returns bound QML VideoOutput video sink.
    [[nodiscard]] auto videoSink() const noexcept -> QVideoSink*;

    /// Binds QML VideoOutput video sink for live frame presentation.
    void setVideoSink(QVideoSink* sink);

    /// Returns configured remote server IP filter ("0.0.0.0" or empty accepts any).
    [[nodiscard]] auto serverHost() const noexcept -> QString;

    /// Sets remote server IP filter for multi-device streaming.
    void setServerHost(const QString& host);

    /// Returns video RTP listen port.
    [[nodiscard]] auto videoPort() const noexcept -> int;

    /// Sets video RTP listen port.
    void setVideoPort(int port);

    /// Returns audio RTP listen port.
    [[nodiscard]] auto audioPort() const noexcept -> int;

    /// Sets audio RTP listen port.
    void setAudioPort(int port);

    /// Returns configured jitter buffer target size in milliseconds.
    [[nodiscard]] auto jitterBufferMs() const noexcept -> int;

    /// Dynamically updates jitter buffer target size in milliseconds.
    void setJitterBufferMs(int ms);

    /// Returns true if old-codec packets flush on payload-type switch.
    [[nodiscard]] auto flushOnCodecSwitch() const noexcept -> bool;

    /// Configures whether old-codec packets flush on payload-type switch.
    void setFlushOnCodecSwitch(bool enabled);

    /// Returns audio volume in [0.0, 1.0].
    [[nodiscard]] auto audioVolume() const noexcept -> double;

    /// Sets audio playback volume in [0.0, 1.0].
    void setAudioVolume(double volume);

    /// Returns true when audio output is muted.
    [[nodiscard]] auto audioMuted() const noexcept -> bool;

    /// Toggles audio output mute state.
    void setAudioMuted(bool muted);

    /// Returns measured end-to-end latency in milliseconds.
    [[nodiscard]] auto endToEndLatencyMs() const noexcept -> double;

    /// Returns video RTP packet loss percentage.
    [[nodiscard]] auto videoPacketLossPercent() const noexcept -> double;

    /// Returns audio RTP packet loss percentage.
    [[nodiscard]] auto audioPacketLossPercent() const noexcept -> double;

    /// Returns video RFC 3550 interarrival jitter in milliseconds.
    [[nodiscard]] auto videoJitterMs() const noexcept -> double;

    /// Returns audio RFC 3550 interarrival jitter in milliseconds.
    [[nodiscard]] auto audioJitterMs() const noexcept -> double;

    /// Returns measured received video bitrate in kbps.
    [[nodiscard]] auto videoBitrateKbps() const noexcept -> double;

    /// Returns measured received audio bitrate in kbps.
    [[nodiscard]] auto audioBitrateKbps() const noexcept -> double;

    /// Returns combined received throughput in kbps.
    [[nodiscard]] auto totalThroughputKbps() const noexcept -> double;

    /// Returns received video RTP packet rate in pkt/s.
    [[nodiscard]] auto videoPacketRatePps() const noexcept -> double;

    /// Returns received audio RTP packet rate in pkt/s.
    [[nodiscard]] auto audioPacketRatePps() const noexcept -> double;

    /// Returns current jitter buffer occupancy in milliseconds.
    [[nodiscard]] auto bufferOccupancyMs() const noexcept -> double;

    /// Returns current jitter buffer fill percentage relative to target depth.
    [[nodiscard]] auto bufferOccupancyPercent() const noexcept -> double;

    /// Returns current number of packets queued in video jitter buffer.
    [[nodiscard]] auto bufferQueuedPackets() const noexcept -> quint64;

    /// Returns cumulative video jitter buffer underflow (stall) count.
    [[nodiscard]] auto bufferUnderflowCount() const noexcept -> quint64;

    /// Returns cumulative late-arrival packet drops.
    [[nodiscard]] auto bufferLateDropCount() const noexcept -> quint64;

    /// Returns cumulative out-of-order packets restored by jitter buffer.
    [[nodiscard]] auto bufferReorderedCount() const noexcept -> quint64;

    /// Returns cumulative old packets flushed during codec switches.
    [[nodiscard]] auto bufferFlushedCount() const noexcept -> quint64;

    /// Returns actual rendered video frame rate in FPS.
    [[nodiscard]] auto renderedVideoFps() const noexcept -> double;

    /// Returns active decoded video frame width.
    [[nodiscard]] auto videoWidth() const noexcept -> int;

    /// Returns active decoded video frame height.
    [[nodiscard]] auto videoHeight() const noexcept -> int;

    /// Returns active detected video codec name.
    [[nodiscard]] auto activeVideoCodec() const noexcept -> QString;

    /// Returns active detected video RTP payload type.
    [[nodiscard]] auto activeVideoPt() const noexcept -> int;

    /// Returns active detected audio codec name.
    [[nodiscard]] auto activeAudioCodec() const noexcept -> QString;

    /// Returns active detected audio RTP payload type.
    [[nodiscard]] auto activeAudioPt() const noexcept -> int;

    /// Returns client process CPU utilization percentage.
    [[nodiscard]] auto clientCpuPercent() const noexcept -> double;

    /// Returns normalized audio output peak level [0.0, 1.0].
    [[nodiscard]] auto audioPeakLevel() const noexcept -> double;

    /// Returns cumulative received video RTP packets.
    [[nodiscard]] auto totalVideoPackets() const noexcept -> quint64;

    /// Returns cumulative received audio RTP packets.
    [[nodiscard]] auto totalAudioPackets() const noexcept -> quint64;

    /// Returns cumulative RTCP Sender Reports received.
    [[nodiscard]] auto rtcpSrReceived() const noexcept -> quint64;

    /// Returns cumulative RTCP Receiver Reports transmitted.
    [[nodiscard]] auto rtcpRrSent() const noexcept -> quint64;

    /// Returns recent timestamped stream transition events.
    [[nodiscard]] auto eventLog() const noexcept -> QStringList;

public slots:
    /// Starts RTP/RTCP client reception using configured ports and buffer settings.
    void startListening();

    /// Stops RTP/RTCP client reception.
    void stopListening();

    /// Starts 1-Hz CSV telemetry logging with scenario tag.
    void startCsvRecording(const QString& scenarioTag);

    /// Stops CSV telemetry logging.
    void stopCsvRecording();

    /// Clears diagnostic event log list.
    void clearEventLog();

    /// Clears current UI error banner message.
    void clearError();

signals:
    /// Emitted when listening state changes.
    void listeningStateChanged();

    /// Emitted when async startup or shutdown busy state changes.
    void busyStateChanged();

    /// Emitted when startup validation or socket error changes.
    void lastErrorChanged();

    /// Emitted when CSV recording state changes.
    void csvRecordingStateChanged();

    /// Emitted when bound QVideoSink changes.
    void videoSinkChanged();

    /// Emitted when configured server IP filter changes.
    void serverHostChanged();

    /// Emitted when video RTP port changes.
    void videoPortChanged();

    /// Emitted when audio RTP port changes.
    void audioPortChanged();

    /// Emitted when target jitter buffer latency changes.
    void jitterBufferMsChanged();

    /// Emitted when codec-switch flush policy changes.
    void flushOnCodecSwitchChanged();

    /// Emitted when audio volume changes.
    void audioVolumeChanged();

    /// Emitted when audio mute state changes.
    void audioMutedChanged();

    /// Emitted every second with fresh telemetry metrics.
    void telemetryUpdated();

    /// Emitted every second with chart point values for QML live graphs.
    void telemetrySampleAppended(int tick, double jitterMs, double occupancyMs, double throughputKbps, double lossPct);

    /// Emitted whenever a diagnostic event is appended or cleared.
    void eventLogChanged();

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace app::gui
