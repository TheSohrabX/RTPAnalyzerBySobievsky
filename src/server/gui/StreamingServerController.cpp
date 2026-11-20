#include "StreamingServerController.h"

#include <QThread>

#include "StreamerConfig.h"
#include "StreamerDaemon.h"

namespace app::gui {

/// Private implementation class encapsulating daemon lifecycle and QThread execution.
class StreamingServerController::Impl {
public:
    explicit Impl(StreamingServerController* parent) : m_parent{parent} {
        m_daemon = new app::server::StreamerDaemon();
        m_daemon->moveToThread(&m_workerThread);

        QObject::connect(&m_workerThread, &QThread::finished, m_daemon, &QObject::deleteLater);

        QObject::connect(m_daemon, &app::server::StreamerDaemon::streamingStateChanged,
                         m_parent, [this](bool active) {
                             m_isStreaming = active;
                             emit m_parent->streamingStateChanged();
                         });

        QObject::connect(m_daemon, &app::server::StreamerDaemon::telemetryUpdated,
                         m_parent, [this](const app::server::StreamerTelemetry& t) {
                             m_telemetry = t;
                             emit m_parent->telemetryUpdated();
                         });

        m_workerThread.start();
    }

    ~Impl() {
        if (m_daemon) {
            QMetaObject::invokeMethod(m_daemon, "stop", Qt::BlockingQueuedConnection);
        }

        m_workerThread.quit();
        m_workerThread.wait();
    }

    void startStreaming() {
        app::server::StreamerConfig config{
            .destinationHost = m_destinationHost,
            .videoPort = static_cast<quint16>(m_videoPort),
            .videoRtcpPort = static_cast<quint16>(m_videoPort + 1),
            .audioPort = static_cast<quint16>(m_audioPort),
            .audioRtcpPort = static_cast<quint16>(m_audioPort + 1),
            .videoSource = (m_videoSourceType == 0) ? app::server::VideoSourceType::Webcam
                                                    : app::server::VideoSourceType::File,
            .videoFilePath = m_videoFilePath,
            .videoCodec = (m_videoCodec == "VP8") ? core::video::VideoCodecType::VP8
                                                  : core::video::VideoCodecType::H264,
            .videoBitrateKbps = static_cast<uint32_t>(m_videoBitrate),
            .videoWidth = 640,
            .videoHeight = 480,
            .videoFps = 30,
            .audioSource = (m_audioSourceType == 0) ? app::server::AudioSourceType::Microphone
                                                    : app::server::AudioSourceType::File,
            .audioFilePath = m_audioFilePath,
            .audioCodec = (m_audioCodec == "PCMU") ? core::audio::AudioCodecType::Pcmu
                                                   : core::audio::AudioCodecType::Opus,
            .audioBitrateKbps = static_cast<uint32_t>(m_audioBitrate),
            .audioSampleRate = 48000,
            .audioChannels = 2
        };

        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, config]() {
            daemon->start(config);
        }, Qt::QueuedConnection);
    }

    void stopStreaming() {
        QMetaObject::invokeMethod(m_daemon, "stop", Qt::QueuedConnection);
    }

    void updateVideoBitrate(int bitrate) {
        m_videoBitrate = bitrate;
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, bitrate]() {
            daemon->setVideoBitrate(static_cast<uint32_t>(bitrate));
        }, Qt::QueuedConnection);
    }

    void updateVideoCodec(const QString& codec) {
        m_videoCodec = codec;
        const auto c = (codec == "VP8") ? core::video::VideoCodecType::VP8
                                        : core::video::VideoCodecType::H264;
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, c]() {
            daemon->setVideoCodec(c);
        }, Qt::QueuedConnection);
    }

    void updateAudioBitrate(int bitrate) {
        m_audioBitrate = bitrate;
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, bitrate]() {
            daemon->setAudioBitrate(static_cast<uint32_t>(bitrate));
        }, Qt::QueuedConnection);
    }

    void updateAudioCodec(const QString& codec) {
        m_audioCodec = codec;
        const auto c = (codec == "PCMU") ? core::audio::AudioCodecType::Pcmu
                                         : core::audio::AudioCodecType::Opus;
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, c]() {
            daemon->setAudioCodec(c);
        }, Qt::QueuedConnection);
    }

    void
    updateVideoResolution(int width, int height)
    {
        m_videoWidth  = width;
        m_videoHeight = height;
        QMetaObject::invokeMethod(
          m_daemon,
          [daemon = m_daemon, width, height]() {
              daemon->setVideoResolution(width, height);
          },
          Qt::QueuedConnection);
    }

    void
    updateVideoFrameRate(int fps)
    {
        m_videoFrameRate = fps;
        QMetaObject::invokeMethod(
          m_daemon,
          [daemon = m_daemon, fps]() { daemon->setVideoFrameRate(fps); },
          Qt::QueuedConnection);
    }

    StreamingServerController* m_parent{nullptr};
    QThread m_workerThread{};
    app::server::StreamerDaemon* m_daemon{nullptr};

    bool                           m_isStreaming {false};
    QString                        m_destinationHost {"127.0.0.1"};
    int                            m_videoPort {5'004};
    int                            m_audioPort {5'006};
    int                            m_videoSourceType {0};
    QString                        m_videoFilePath {};
    QString                        m_videoCodec {"H264"};
    int                            m_videoBitrate {2'000};
    int                            m_audioSourceType {0};
    QString                        m_audioFilePath {};
    QString                        m_audioCodec {"Opus"};
    int                            m_audioBitrate {64};
    int                            m_videoFrameRate {30};
    int                            m_videoWidth {640};
    int                            m_videoHeight {480};
    app::server::StreamerTelemetry m_telemetry{};
};

/// Constructs server GUI controller.
StreamingServerController::StreamingServerController(QObject* parent)
    : QObject{parent}, m_impl{std::make_unique<Impl>(this)} {
}

/// Destructor.
StreamingServerController::~StreamingServerController() = default;

/// Checks if currently streaming.
auto StreamingServerController::isStreaming() const noexcept -> bool {
    return m_impl->m_isStreaming;
}

/// Gets destination host.
auto StreamingServerController::destinationHost() const noexcept -> QString {
    return m_impl->m_destinationHost;
}

/// Sets destination host.
void StreamingServerController::setDestinationHost(const QString& host) {
    if (m_impl->m_destinationHost != host) {
        m_impl->m_destinationHost = host;
        emit destinationHostChanged();
    }
}

/// Gets video port.
auto StreamingServerController::videoPort() const noexcept -> int {
    return m_impl->m_videoPort;
}

/// Sets video port.
void StreamingServerController::setVideoPort(int port) {
    if (m_impl->m_videoPort != port) {
        m_impl->m_videoPort = port;
        emit videoPortChanged();
    }
}

/// Gets audio port.
auto StreamingServerController::audioPort() const noexcept -> int {
    return m_impl->m_audioPort;
}

/// Sets audio port.
void StreamingServerController::setAudioPort(int port) {
    if (m_impl->m_audioPort != port) {
        m_impl->m_audioPort = port;
        emit audioPortChanged();
    }
}

/// Gets video source type.
auto StreamingServerController::videoSourceType() const noexcept -> int {
    return m_impl->m_videoSourceType;
}

/// Sets video source type.
void StreamingServerController::setVideoSourceType(int type) {
    if (m_impl->m_videoSourceType != type) {
        m_impl->m_videoSourceType = type;
        emit videoSourceTypeChanged();
    }
}

/// Gets video file path.
auto StreamingServerController::videoFilePath() const noexcept -> QString {
    return m_impl->m_videoFilePath;
}

/// Sets video file path.
void StreamingServerController::setVideoFilePath(const QString& path) {
    if (m_impl->m_videoFilePath != path) {
        m_impl->m_videoFilePath = path;
        emit videoFilePathChanged();
    }
}

/// Gets video codec.
auto StreamingServerController::videoCodec() const noexcept -> QString {
    return m_impl->m_videoCodec;
}

/// Sets video codec.
void StreamingServerController::setVideoCodec(const QString& codec) {
    if (m_impl->m_videoCodec != codec) {
        m_impl->updateVideoCodec(codec);
        emit videoCodecChanged();
    }
}

/// Gets video bitrate.
auto StreamingServerController::videoBitrate() const noexcept -> int {
    return m_impl->m_videoBitrate;
}

/// Sets video bitrate.
void StreamingServerController::setVideoBitrate(int bitrate) {
    if (m_impl->m_videoBitrate != bitrate) {
        m_impl->updateVideoBitrate(bitrate);
        emit videoBitrateChanged();
    }
}

/// Gets audio source type.
auto StreamingServerController::audioSourceType() const noexcept -> int {
    return m_impl->m_audioSourceType;
}

/// Sets audio source type.
void StreamingServerController::setAudioSourceType(int type) {
    if (m_impl->m_audioSourceType != type) {
        m_impl->m_audioSourceType = type;
        emit audioSourceTypeChanged();
    }
}

/// Gets audio file path.
auto StreamingServerController::audioFilePath() const noexcept -> QString {
    return m_impl->m_audioFilePath;
}

/// Sets audio file path.
void StreamingServerController::setAudioFilePath(const QString& path) {
    if (m_impl->m_audioFilePath != path) {
        m_impl->m_audioFilePath = path;
        emit audioFilePathChanged();
    }
}

/// Gets audio codec.
auto StreamingServerController::audioCodec() const noexcept -> QString {
    return m_impl->m_audioCodec;
}

/// Sets audio codec.
void StreamingServerController::setAudioCodec(const QString& codec) {
    if (m_impl->m_audioCodec != codec) {
        m_impl->updateAudioCodec(codec);
        emit audioCodecChanged();
    }
}

/// Gets audio bitrate.
auto StreamingServerController::audioBitrate() const noexcept -> int {
    return m_impl->m_audioBitrate;
}

/// Sets audio bitrate.
void StreamingServerController::setAudioBitrate(int bitrate) {
    if (m_impl->m_audioBitrate != bitrate) {
        m_impl->updateAudioBitrate(bitrate);
        emit audioBitrateChanged();
    }
}

/// Gets cumulative packets transmitted.
auto StreamingServerController::totalPacketsSent() const noexcept -> quint64 {
    return m_impl->m_telemetry.totalVideoPacketsSent + m_impl->m_telemetry.totalAudioPacketsSent;
}

/// Gets cumulative bytes transmitted.
auto StreamingServerController::totalBytesSent() const noexcept -> quint64 {
    return m_impl->m_telemetry.totalVideoBytesSent + m_impl->m_telemetry.totalAudioBytesSent;
}

/// Gets current bitrate in kbps.
auto StreamingServerController::currentBitrateKbps() const noexcept -> double {
    return m_impl->m_telemetry.currentBitrateKbps;
}

void
StreamingServerController::setVideoFramerate(int framerate)
{
    if(m_impl->m_videoFrameRate != framerate)
    {
        m_impl->updateVideoFrameRate(framerate);
        emit videoFramerateChanged();
    }
}

auto
StreamingServerController::videoFramerate() const noexcept -> int
{
    return m_impl->m_videoFrameRate;
}

void
StreamingServerController::setVideoResolution(int width, int height)
{
    if(m_impl->m_videoWidth != width || m_impl->m_videoHeight != height)
    {
        m_impl->updateVideoResolution(width, height);
        emit videoResolutionChanged(width, height);
        emit videoWidthChanged();
        emit videoHeightChanged();
    }
}

void
StreamingServerController::setVideoWidth(int width)
{
    if(m_impl->m_videoWidth != width)
    {
        m_impl->updateVideoResolution(width, m_impl->m_videoHeight);
        emit videoResolutionChanged(width, m_impl->m_videoHeight);
        emit videoWidthChanged();
    }
}

auto
StreamingServerController::videoWidth() const noexcept -> int
{
    return m_impl->m_videoWidth;
}

void
StreamingServerController::setVideoHeight(int height)
{
    if(m_impl->m_videoHeight != height)
    {
        m_impl->updateVideoResolution(m_impl->m_videoWidth, height);
        emit videoResolutionChanged(m_impl->m_videoWidth, height);
        emit videoHeightChanged();
    }
}

auto
StreamingServerController::videoHeight() const noexcept -> int
{
    return m_impl->m_videoHeight;
}

/// Starts streaming using configured parameters.
void StreamingServerController::startStreaming() {
    m_impl->startStreaming();
}

/// Stops streaming.
void StreamingServerController::stopStreaming() {
    m_impl->stopStreaming();
}

} // namespace app::gui
