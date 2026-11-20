#pragma once

#include <memory>

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace app::gui {

/// Thin QML bridge controller exposing streaming server operations and state to QML.
class StreamingServerController : public QObject {
    Q_OBJECT
    QML_ELEMENT

    // clang-format off
    Q_PROPERTY(bool isStreaming READ isStreaming NOTIFY streamingStateChanged)
    Q_PROPERTY(QString destinationHost READ destinationHost WRITE setDestinationHost NOTIFY destinationHostChanged)
    Q_PROPERTY(int videoPort READ videoPort WRITE setVideoPort NOTIFY videoPortChanged)
    Q_PROPERTY(int audioPort READ audioPort WRITE setAudioPort NOTIFY audioPortChanged)
    Q_PROPERTY(int videoSourceType READ videoSourceType WRITE setVideoSourceType NOTIFY videoSourceTypeChanged)
    Q_PROPERTY(QString videoFilePath READ videoFilePath WRITE setVideoFilePath NOTIFY videoFilePathChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec WRITE setVideoCodec NOTIFY videoCodecChanged)
    Q_PROPERTY(int videoBitrate READ videoBitrate WRITE setVideoBitrate NOTIFY videoBitrateChanged)
    Q_PROPERTY(int audioSourceType READ audioSourceType WRITE setAudioSourceType NOTIFY audioSourceTypeChanged)
    Q_PROPERTY(QString audioFilePath READ audioFilePath WRITE setAudioFilePath NOTIFY audioFilePathChanged)
    Q_PROPERTY(QString audioCodec READ audioCodec WRITE setAudioCodec NOTIFY audioCodecChanged)
    Q_PROPERTY(int audioBitrate READ audioBitrate WRITE setAudioBitrate NOTIFY audioBitrateChanged)
    Q_PROPERTY(quint64 totalPacketsSent READ totalPacketsSent NOTIFY telemetryUpdated)
    Q_PROPERTY(quint64 totalBytesSent READ totalBytesSent NOTIFY telemetryUpdated)
    Q_PROPERTY(double currentBitrateKbps READ currentBitrateKbps NOTIFY telemetryUpdated)
    Q_PROPERTY(int videoWidth READ videoWidth WRITE setVideoWidth NOTIFY videoWidthChanged)
    Q_PROPERTY(int videoHeight READ videoHeight WRITE setVideoHeight NOTIFY videoHeightChanged)
    Q_PROPERTY(int videoFrameRate READ videoFramerate WRITE setVideoFramerate NOTIFY videoFramerateChanged)
    // clang-format on

public:
    /// Constructs server GUI controller.
    explicit StreamingServerController(QObject* parent = nullptr);

    /// Destructor stops worker thread and cleans up daemon.
    ~StreamingServerController() override;

    /// Checks if currently streaming.
    [[nodiscard]]
    auto isStreaming() const noexcept -> bool;

    /// Gets destination host.
    [[nodiscard]]
    auto destinationHost() const noexcept -> QString;

    /// Sets destination host.
    void setDestinationHost(const QString& host);

    /// Gets video port.
    [[nodiscard]]
    auto videoPort() const noexcept -> int;

    /// Sets video port.
    void setVideoPort(int port);

    /// Gets audio port.
    [[nodiscard]]
    auto audioPort() const noexcept -> int;

    /// Sets audio port.
    void setAudioPort(int port);

    /// Gets video source type (0: Webcam, 1: File).
    [[nodiscard]]
    auto videoSourceType() const noexcept -> int;

    /// Sets video source type.
    void setVideoSourceType(int type);

    /// Gets video file path.
    [[nodiscard]]
    auto videoFilePath() const noexcept -> QString;

    /// Sets video file path.
    void setVideoFilePath(const QString& path);

    /// Gets video codec ("H264" or "VP8").
    [[nodiscard]]
    auto videoCodec() const noexcept -> QString;

    /// Sets video codec.
    void setVideoCodec(const QString& codec);

    /// Gets video bitrate in kbps.
    [[nodiscard]]
    auto videoBitrate() const noexcept -> int;

    /// Sets video bitrate in kbps.
    void setVideoBitrate(int bitrate);

    /// Gets audio source type (0: Mic, 1: File).
    [[nodiscard]]
    auto audioSourceType() const noexcept -> int;

    /// Sets audio source type.
    void setAudioSourceType(int type);

    /// Gets audio file path.
    [[nodiscard]]
    auto audioFilePath() const noexcept -> QString;

    /// Sets audio file path.
    void setAudioFilePath(const QString& path);

    /// Gets audio codec ("Opus" or "PCMU").
    [[nodiscard]]
    auto audioCodec() const noexcept -> QString;

    /// Sets audio codec.
    void setAudioCodec(const QString& codec);

    /// Gets audio bitrate in kbps.
    [[nodiscard]]
    auto audioBitrate() const noexcept -> int;

    /// Sets audio bitrate in kbps.
    void setAudioBitrate(int bitrate);

    /// Gets cumulative packets transmitted.
    [[nodiscard]]
    auto totalPacketsSent() const noexcept -> quint64;

    /// Gets cumulative bytes transmitted.
    [[nodiscard]]
    auto totalBytesSent() const noexcept -> quint64;

    /// Gets current bitrate in kbps.
    [[nodiscard]]
    auto currentBitrateKbps() const noexcept -> double;

    /// Sets video framerate in fps.
    void setVideoFramerate(int framerate);

    /// Gets video framerate in fps.
    [[nodiscard]]
    auto             videoFramerate() const noexcept -> int;

    /// Sets video resolution (width x height).
    Q_INVOKABLE void setVideoResolution(int width, int height);

    /// Sets video width.
    void             setVideoWidth(int width);

    /// Gets video width.
    [[nodiscard]]
    auto videoWidth() const noexcept -> int;

    /// Sets video height.
    void setVideoHeight(int height);

    /// Gets video height.
    [[nodiscard]]
    auto videoHeight() const noexcept -> int;


public slots:
    /// Starts streaming using configured parameters.
    void startStreaming();

    /// Stops streaming.
    void stopStreaming();

signals:
    /// Emitted when streaming state changes.
    void streamingStateChanged();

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

    /// Emitted when audio source type changes.
    void audioSourceTypeChanged();

    /// Emitted when audio file path changes.
    void audioFilePathChanged();

    /// Emitted when audio codec changes.
    void audioCodecChanged();

    /// Emitted when audio bitrate changes.
    void audioBitrateChanged();

    /// Emitted when telemetry is updated.
    void telemetryUpdated();

    /// Emitted when video framerate changes.
    void videoFramerateChanged();

    /// Emitted when video resolution changes.
    void videoResolutionChanged(int width, int height);

    /// Emitted when video width changes.
    void videoWidthChanged();

    /// Emitted when video height changes.
    void videoHeightChanged();

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace app::gui
