#pragma once

#include <memory>

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace app::gui {

/// Thin QML bridge controller exposing streaming server operations and telemetry to QML.
class StreamingServerController : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // clang-format off
    Q_PROPERTY(bool isStreaming READ isStreaming NOTIFY streamingStateChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyStateChanged)
    Q_PROPERTY(QString busyMessage READ busyMessage NOTIFY busyStateChanged)
    Q_PROPERTY(bool isCsvRecording READ isCsvRecording NOTIFY csvRecordingStateChanged)
    Q_PROPERTY(QString destinationHost READ destinationHost WRITE setDestinationHost NOTIFY destinationHostChanged)
    Q_PROPERTY(int videoPort READ videoPort WRITE setVideoPort NOTIFY videoPortChanged)
    Q_PROPERTY(int audioPort READ audioPort WRITE setAudioPort NOTIFY audioPortChanged)
    Q_PROPERTY(int videoSourceType READ videoSourceType WRITE setVideoSourceType NOTIFY videoSourceTypeChanged)
    Q_PROPERTY(QString videoFilePath READ videoFilePath WRITE setVideoFilePath NOTIFY videoFilePathChanged)
    Q_PROPERTY(bool videoFileExists READ videoFileExists NOTIFY videoFilePathChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec WRITE setVideoCodec NOTIFY videoCodecChanged)
    Q_PROPERTY(int videoBitrate READ videoBitrate WRITE setVideoBitrate NOTIFY videoBitrateChanged)
    Q_PROPERTY(int videoWidth READ videoWidth WRITE setVideoWidth NOTIFY videoWidthChanged)
    Q_PROPERTY(int videoHeight READ videoHeight WRITE setVideoHeight NOTIFY videoHeightChanged)
    Q_PROPERTY(int videoFrameRate READ videoFramerate WRITE setVideoFramerate NOTIFY videoFramerateChanged)
    Q_PROPERTY(int audioSourceType READ audioSourceType WRITE setAudioSourceType NOTIFY audioSourceTypeChanged)
    Q_PROPERTY(QString audioFilePath READ audioFilePath WRITE setAudioFilePath NOTIFY audioFilePathChanged)
    Q_PROPERTY(bool audioFileExists READ audioFileExists NOTIFY audioFilePathChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString audioCodec READ audioCodec WRITE setAudioCodec NOTIFY audioCodecChanged)
    Q_PROPERTY(QString audioQuality READ audioQuality WRITE setAudioQuality NOTIFY audioQualityChanged)
    Q_PROPERTY(int audioBitrate READ audioBitrate WRITE setAudioBitrate NOTIFY audioBitrateChanged)
    Q_PROPERTY(quint64 totalPacketsSent READ totalPacketsSent NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 totalBytesSent READ totalBytesSent NOTIFY telemetryUpdated)
    Q_PROPERTY(double currentBitrateKbps READ currentBitrateKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(double videoPacketRatePps READ videoPacketRatePps NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioPacketRatePps READ audioPacketRatePps NOTIFY telemetryUpdated)
    Q_PROPERTY(double videoBitrateActualKbps READ videoBitrateActualKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioBitrateActualKbps READ audioBitrateActualKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(double serverCpuPercent READ serverCpuPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(double remoteLossPercent READ remoteLossPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(double remoteJitterMs READ remoteJitterMs NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioRemoteLossPercent READ audioRemoteLossPercent NOTIFY telemetryUpdated)
    Q_PROPERTY(double audioRemoteJitterMs READ audioRemoteJitterMs NOTIFY telemetryUpdated)
    Q_PROPERTY(double roundTripTimeMs READ roundTripTimeMs NOTIFY telemetryUpdated)
    // clang-format on

public:
    /// Constructs server GUI controller.
    explicit StreamingServerController(QObject* parent = nullptr);

    /// Destructor stops worker thread and cleans up daemon.
    ~StreamingServerController() override;

    /// Checks if currently streaming.
    [[nodiscard]] auto isStreaming() const noexcept -> bool;

    /// Checks if server is starting or stopping pipelines asynchronously.
    [[nodiscard]] auto isBusy() const noexcept -> bool;

    /// Returns status label displayed on the global loading overlay.
    [[nodiscard]] auto busyMessage() const noexcept -> QString;

    /// Checks if CSV telemetry logging is active.
    [[nodiscard]] auto isCsvRecording() const noexcept -> bool;

    /// Gets destination host.
    [[nodiscard]] auto destinationHost() const noexcept -> QString;

    /// Sets destination host.
    void setDestinationHost(const QString& host);

    /// Gets video port.
    [[nodiscard]] auto videoPort() const noexcept -> int;

    /// Sets video port.
    void setVideoPort(int port);

    /// Gets audio port.
    [[nodiscard]] auto audioPort() const noexcept -> int;

    /// Sets audio port.
    void setAudioPort(int port);

    /// Gets video source type (0: Webcam, 1: File).
    [[nodiscard]] auto videoSourceType() const noexcept -> int;

    /// Sets video source type.
    void setVideoSourceType(int type);

    /// Gets video file path.
    [[nodiscard]] auto videoFilePath() const noexcept -> QString;

    /// Returns true if the currently selected video file exists on disk.
    [[nodiscard]] auto videoFileExists() const noexcept -> bool;

    /// Sets video file path (normalizes file:// URLs).
    void setVideoFilePath(const QString& path);

    /// Gets video codec ("H264" or "VP8").
    [[nodiscard]] auto videoCodec() const noexcept -> QString;

    /// Sets video codec dynamically.
    void setVideoCodec(const QString& codec);

    /// Gets video bitrate in kbps.
    [[nodiscard]] auto videoBitrate() const noexcept -> int;

    /// Sets video bitrate in kbps dynamically.
    void setVideoBitrate(int bitrate);

    /// Gets video width in pixels.
    [[nodiscard]] auto videoWidth() const noexcept -> int;

    /// Sets video width dynamically.
    void setVideoWidth(int width);

    /// Gets video height in pixels.
    [[nodiscard]] auto videoHeight() const noexcept -> int;

    /// Sets video height dynamically.
    void setVideoHeight(int height);

    /// Gets video framerate in fps.
    [[nodiscard]] auto videoFramerate() const noexcept -> int;

    /// Sets video framerate in fps dynamically.
    void setVideoFramerate(int framerate);

    /// Sets video resolution (width x height) atomically.
    Q_INVOKABLE void setVideoResolution(int width, int height);

    /// Gets audio source type (0: Mic, 1: File).
    [[nodiscard]] auto audioSourceType() const noexcept -> int;

    /// Sets audio source type.
    void setAudioSourceType(int type);

    /// Gets audio file path.
    [[nodiscard]] auto audioFilePath() const noexcept -> QString;

    /// Returns true if the currently selected audio file exists on disk.
    [[nodiscard]] auto audioFileExists() const noexcept -> bool;

    /// Sets audio file path (normalizes file:// URLs).
    void setAudioFilePath(const QString& path);

    /// Returns most recent validation or streaming error message.
    [[nodiscard]] auto lastError() const noexcept -> QString;

    /// Gets audio codec ("Opus" or "PCMU").
    [[nodiscard]] auto audioCodec() const noexcept -> QString;

    /// Sets audio codec dynamically.
    void setAudioCodec(const QString& codec);

    /// Gets audio quality profile ("Voice" or "Music").
    [[nodiscard]] auto audioQuality() const noexcept -> QString;

    /// Sets audio quality profile dynamically.
    void setAudioQuality(const QString& quality);

    /// Gets audio bitrate in kbps.
    [[nodiscard]] auto audioBitrate() const noexcept -> int;

    /// Sets audio bitrate in kbps dynamically.
    void setAudioBitrate(int bitrate);

    /// Gets cumulative RTP packets transmitted.
    [[nodiscard]] auto totalPacketsSent() const noexcept -> quint64;

    /// Gets cumulative wire bytes transmitted.
    [[nodiscard]] auto totalBytesSent() const noexcept -> quint64;

    /// Gets combined effective outgoing bitrate in kbps.
    [[nodiscard]] auto currentBitrateKbps() const noexcept -> double;

    /// Gets video RTP packet rate in packets per second.
    [[nodiscard]] auto videoPacketRatePps() const noexcept -> double;

    /// Gets audio RTP packet rate in packets per second.
    [[nodiscard]] auto audioPacketRatePps() const noexcept -> double;

    /// Gets actual measured video output bitrate in kbps.
    [[nodiscard]] auto videoBitrateActualKbps() const noexcept -> double;

    /// Gets actual measured audio output bitrate in kbps.
    [[nodiscard]] auto audioBitrateActualKbps() const noexcept -> double;

    /// Gets server process CPU utilization percentage.
    [[nodiscard]] auto serverCpuPercent() const noexcept -> double;

    /// Gets remote packet loss percentage reported via RTCP RR.
    [[nodiscard]] auto remoteLossPercent() const noexcept -> double;

    /// Gets remote interarrival jitter in ms reported via video RTCP RR.
    [[nodiscard]] auto remoteJitterMs() const noexcept -> double;

    /// Gets remote packet loss percentage reported via audio RTCP RR.
    [[nodiscard]] auto audioRemoteLossPercent() const noexcept -> double;

    /// Gets remote interarrival jitter in ms reported via audio RTCP RR.
    [[nodiscard]] auto audioRemoteJitterMs() const noexcept -> double;

    /// Gets round-trip time in ms computed from RTCP SR/RR.
    [[nodiscard]] auto roundTripTimeMs() const noexcept -> double;

public slots:
    /// Starts streaming using all currently configured parameters.
    void startStreaming();

    /// Stops streaming session.
    void stopStreaming();

    /// Starts CSV telemetry recording under experiments directory.
    void startCsvRecording(const QString& scenarioTag);

    /// Stops CSV telemetry recording.
    void stopCsvRecording();

    /// Populates bundled benchmark video and audio files if present on disk.
    void loadDefaultBenchmarkFiles();

    /// Clears current UI error banner message.
    void clearError();

signals:
    /// Emitted when validation or streaming error changes.
    void lastErrorChanged();

    /// Emitted when streaming state changes.
    void streamingStateChanged();

    /// Emitted when async startup or shutdown busy state changes.
    void busyStateChanged();

    /// Emitted when CSV recording state changes.
    void csvRecordingStateChanged();

    /// Emitted when destination host changes.
    void destinationHostChanged();

    /// Emitted when video port changes.
    void videoPortChanged();

    /// Emitted when audio port changes.
    void audioPortChanged();

    /// Emitted when video source type changes.
    void videoSourceTypeChanged();

    /// Emitted when video file path changes.
    void videoFilePathChanged();

    /// Emitted when video codec changes.
    void videoCodecChanged();

    /// Emitted when video bitrate changes.
    void videoBitrateChanged();

    /// Emitted when video width changes.
    void videoWidthChanged();

    /// Emitted when video height changes.
    void videoHeightChanged();

    /// Emitted when video framerate changes.
    void videoFramerateChanged();

    /// Emitted when video resolution changes.
    void videoResolutionChanged(int width, int height);

    /// Emitted when audio source type changes.
    void audioSourceTypeChanged();

    /// Emitted when audio file path changes.
    void audioFilePathChanged();

    /// Emitted when audio codec changes.
    void audioCodecChanged();

    /// Emitted when audio quality profile changes.
    void audioQualityChanged();

    /// Emitted when audio bitrate changes.
    void audioBitrateChanged();

    /// Emitted when telemetry snapshot updates.
    void telemetryUpdated();

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace app::gui
