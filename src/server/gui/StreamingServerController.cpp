#include "StreamingServerController.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QThread>
#include <QUrl>

#include "StreamerConfig.h"
#include "StreamerDaemon.h"

namespace app::gui {

namespace {

/// Normalizes QML file dialog URLs to local filesystem paths.
auto normalizeFilePath(const QString& rawPath) -> QString {
    if (rawPath.startsWith(QStringLiteral("file:"))) {
        return QUrl(rawPath).toLocalFile();
    }

    return QDir::fromNativeSeparators(rawPath.trimmed());
}

/// Checks whether a local filesystem file exists and is readable.
auto fileExistsOnDisk(const QString& path) noexcept -> bool {
    if (path.isEmpty()) {
        return false;
    }

    const QFileInfo info{path};
    return info.exists() && info.isFile();
}

/// Locates the first existing bundled media fixture candidate on disk.
auto findBundledFixture(const QStringList& relativeCandidates) -> QString {
    QStringList roots{};
#ifdef DEFAULT_PROJECT_FIXTURES_DIR
    roots << QStringLiteral(DEFAULT_PROJECT_FIXTURES_DIR);
#endif
    const QString appDir = QCoreApplication::applicationDirPath();
    roots << (appDir + QStringLiteral("/tests/fixtures"))
          << (appDir + QStringLiteral("/../tests/fixtures"))
          << (appDir + QStringLiteral("/../../tests/fixtures"));

    for (const QString& root : roots) {
        for (const QString& rel : relativeCandidates) {
            const QString candidate = QDir::cleanPath(root + QLatin1Char('/') + rel);

            if (fileExistsOnDisk(candidate)) {
                return candidate;
            }
        }
    }

    return {};
}

/// Sanitizes an experiment tag into a safe CSV filename.
auto makeServerCsvPath(const QString& scenarioTag) -> QString {
    QString clean = scenarioTag.trimmed();

    if (clean.isEmpty()) {
        clean = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    }

    clean.replace(' ', '_');
    return QStringLiteral("experiments/server_") + clean + QStringLiteral(".csv");
}

} // namespace

/// Private implementation encapsulating daemon worker thread and configuration state.
class StreamingServerController::Impl {
public:
    /// Spawns background worker thread and connects daemon signals.
    explicit Impl(StreamingServerController* parent) : m_parent{parent} {
        m_daemon = new app::server::StreamerDaemon();
        m_daemon->moveToThread(&m_workerThread);
        QObject::connect(&m_workerThread, &QThread::finished, m_daemon, &QObject::deleteLater);

        QObject::connect(m_daemon, &app::server::StreamerDaemon::streamingStateChanged, m_parent,
                         [this](bool active) {
                             m_isStreaming = active;

                             if (active && !m_lastError.isEmpty()) {
                                 m_lastError.clear();
                                 emit m_parent->lastErrorChanged();
                             }

                             emit m_parent->streamingStateChanged();
                         });

        QObject::connect(m_daemon, &app::server::StreamerDaemon::errorOccurred, m_parent,
                         [this](const QString& message) {
                             m_lastError = message;
                             emit m_parent->lastErrorChanged();
                         });

        QObject::connect(m_daemon, &app::server::StreamerDaemon::csvRecordingStateChanged, m_parent,
                         [this](bool active) {
                             m_isCsvRecording = active;
                             emit m_parent->csvRecordingStateChanged();
                         });

        QObject::connect(m_daemon, &app::server::StreamerDaemon::telemetryUpdated, m_parent,
                         [this](const app::server::StreamerTelemetry& t) {
                             m_telemetry = t;
                             emit m_parent->telemetryUpdated();
                         });

        m_workerThread.start();
        loadDefaultFixtures();
    }

    /// Populates default benchmark video and audio files if found on disk.
    void loadDefaultFixtures() {
        const QString defVideo =
            findBundledFixture({QStringLiteral("benchmark/test_720p30_60s.mp4"), QStringLiteral("sample_video.mp4")});

        const QString defAudio =
            findBundledFixture({QStringLiteral("benchmark/test_48k_stereo_60s.wav"), QStringLiteral("sample_audio.wav")});

        if (!defVideo.isEmpty()) {
            m_videoFilePath = defVideo;
        }

        if (!defAudio.isEmpty()) {
            m_audioFilePath = defAudio;
        }
    }

    /// Stops daemon synchronously and joins worker thread.
    ~Impl() {
        if (m_daemon) {
            QMetaObject::invokeMethod(m_daemon, "stop", Qt::BlockingQueuedConnection);
        }

        m_workerThread.quit();
        m_workerThread.wait();
    }

    /// Builds current StreamerConfig snapshot from controller properties.
    [[nodiscard]] auto buildConfig() const -> app::server::StreamerConfig {
        return app::server::StreamerConfig{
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
            .videoWidth = m_videoWidth,
            .videoHeight = m_videoHeight,
            .videoFps = m_videoFrameRate,
            .audioSource = (m_audioSourceType == 0) ? app::server::AudioSourceType::Microphone
                                                    : app::server::AudioSourceType::File,
            .audioFilePath = m_audioFilePath,
            .audioCodec = (m_audioCodec == "PCMU") ? core::audio::AudioCodecType::Pcmu
                                                   : core::audio::AudioCodecType::Opus,
            .audioQuality = (m_audioQuality == "Voice") ? core::audio::AudioQualityProfile::Voice
                                                        : core::audio::AudioQualityProfile::Music,
            .audioBitrateKbps = static_cast<uint32_t>(m_audioBitrate),
            .audioSampleRate = 48000,
            .audioChannels = 2
        };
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

    /// Starts streaming asynchronously on worker thread.
    void startStreaming() {
        if (m_isBusy) {
            return;
        }

        beginBusy(QStringLiteral("Initializing encoders, RTP payloaders & sockets..."));
        const auto config = buildConfig();
        QPointer<StreamingServerController> guard{m_parent};

        QMetaObject::invokeMethod(
            m_daemon,
            [daemon = m_daemon, config, guard, this]() {
                daemon->start(config);

                if (guard) {
                    QMetaObject::invokeMethod(guard, [this]() { endBusy(); }, Qt::QueuedConnection);
                }
            },
            Qt::QueuedConnection);
    }

    /// Stops streaming asynchronously on worker thread.
    void stopStreaming() {
        if (m_isBusy) {
            return;
        }

        beginBusy(QStringLiteral("Stopping broadcast pipelines & closing sockets..."));
        QPointer<StreamingServerController> guard{m_parent};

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

    /// Updates video bitrate live on worker thread.
    void updateVideoBitrate(int bitrate) {
        m_videoBitrate = bitrate;

        QMetaObject::invokeMethod(
            m_daemon, [daemon = m_daemon, bitrate]() { daemon->setVideoBitrate(static_cast<uint32_t>(bitrate)); },
            Qt::QueuedConnection);
    }

    /// Updates video codec live on worker thread.
    void updateVideoCodec(const QString& codec) {
        m_videoCodec = codec;
        const auto c = (codec == "VP8") ? core::video::VideoCodecType::VP8 : core::video::VideoCodecType::H264;
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, c]() { daemon->setVideoCodec(c); },
                                  Qt::QueuedConnection);
    }

    /// Updates video resolution live on worker thread.
    void updateVideoResolution(int width, int height) {
        m_videoWidth = width;
        m_videoHeight = height;

        QMetaObject::invokeMethod(
            m_daemon,
            [daemon = m_daemon, width, height]() {
                daemon->setVideoResolution(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
            },
            Qt::QueuedConnection);
    }

    /// Updates video framerate live on worker thread.
    void updateVideoFrameRate(int fps) {
        m_videoFrameRate = fps;

        QMetaObject::invokeMethod(
            m_daemon, [daemon = m_daemon, fps]() { daemon->setVideoFrameRate(static_cast<uint32_t>(fps)); },
            Qt::QueuedConnection);
    }

    /// Updates audio bitrate live on worker thread.
    void updateAudioBitrate(int bitrate) {
        m_audioBitrate = bitrate;

        QMetaObject::invokeMethod(
            m_daemon, [daemon = m_daemon, bitrate]() { daemon->setAudioBitrate(static_cast<uint32_t>(bitrate)); },
            Qt::QueuedConnection);
    }

    /// Updates audio codec live on worker thread.
    void updateAudioCodec(const QString& codec) {
        m_audioCodec = codec;
        const auto c = (codec == "PCMU") ? core::audio::AudioCodecType::Pcmu : core::audio::AudioCodecType::Opus;
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, c]() { daemon->setAudioCodec(c); },
                                  Qt::QueuedConnection);
    }

    /// Updates audio quality profile live on worker thread.
    void updateAudioQuality(const QString& quality) {
        m_audioQuality = quality;
        const auto q = (quality == "Voice") ? core::audio::AudioQualityProfile::Voice
                                            : core::audio::AudioQualityProfile::Music;

        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, q]() { daemon->setAudioQualityProfile(q); },
                                  Qt::QueuedConnection);
    }

    /// Starts CSV logging asynchronously on worker thread.
    void startCsvRecording(const QString& tag) {
        const QString path = makeServerCsvPath(tag);
        QMetaObject::invokeMethod(m_daemon, [daemon = m_daemon, path]() { daemon->startCsvRecording(path); },
                                  Qt::QueuedConnection);
    }

    /// Stops CSV logging asynchronously on worker thread.
    void stopCsvRecording() {
        QMetaObject::invokeMethod(m_daemon, "stopCsvRecording", Qt::QueuedConnection);
    }

    StreamingServerController* m_parent{nullptr};
    QThread m_workerThread{};
    app::server::StreamerDaemon* m_daemon{nullptr};

    bool m_isStreaming{false};
    bool m_isBusy{false};
    QString m_busyMessage{};
    bool m_isCsvRecording{false};
    QString m_destinationHost{"127.0.0.1"};
    int m_videoPort{5004};
    int m_audioPort{5006};
    int m_videoSourceType{0};
    QString m_videoFilePath{};
    QString m_videoCodec{"H264"};
    int m_videoBitrate{2000};
    int m_videoWidth{640};
    int m_videoHeight{480};
    int m_videoFrameRate{30};
    int m_audioSourceType{0};
    QString m_audioFilePath{};
    QString m_audioCodec{"Opus"};
    QString m_audioQuality{"Music"};
    int m_audioBitrate{64};
    QString m_lastError{};
    app::server::StreamerTelemetry m_telemetry{};
};

/// Constructs server GUI controller.
StreamingServerController::StreamingServerController(QObject* parent)
    : QObject{parent}, m_impl{std::make_unique<Impl>(this)} {
}

/// Destructor stops worker thread and cleans up daemon.
StreamingServerController::~StreamingServerController() = default;

/// Checks if currently streaming.
auto StreamingServerController::isStreaming() const noexcept -> bool {
    return m_impl->m_isStreaming;
}

/// Checks if server is starting or stopping pipelines asynchronously.
auto StreamingServerController::isBusy() const noexcept -> bool {
    return m_impl->m_isBusy;
}

/// Returns status label displayed on the global loading overlay.
auto StreamingServerController::busyMessage() const noexcept -> QString {
    return m_impl->m_busyMessage;
}

/// Checks if CSV telemetry logging is active.
auto StreamingServerController::isCsvRecording() const noexcept -> bool {
    return m_impl->m_isCsvRecording;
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

/// Gets video source type (0: Webcam, 1: File).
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

/// Returns true if the currently selected video file exists on disk.
auto StreamingServerController::videoFileExists() const noexcept -> bool {
    return fileExistsOnDisk(m_impl->m_videoFilePath);
}

/// Sets video file path (normalizes file:// URLs).
void StreamingServerController::setVideoFilePath(const QString& path) {
    const QString normalized = normalizeFilePath(path);

    if (m_impl->m_videoFilePath != normalized) {
        m_impl->m_videoFilePath = normalized;
        emit videoFilePathChanged();
    }
}

/// Gets video codec ("H264" or "VP8").
auto StreamingServerController::videoCodec() const noexcept -> QString {
    return m_impl->m_videoCodec;
}

/// Sets video codec dynamically.
void StreamingServerController::setVideoCodec(const QString& codec) {
    if (m_impl->m_videoCodec != codec) {
        m_impl->updateVideoCodec(codec);
        emit videoCodecChanged();
    }
}

/// Gets video bitrate in kbps.
auto StreamingServerController::videoBitrate() const noexcept -> int {
    return m_impl->m_videoBitrate;
}

/// Sets video bitrate in kbps dynamically.
void StreamingServerController::setVideoBitrate(int bitrate) {
    if (m_impl->m_videoBitrate != bitrate) {
        m_impl->updateVideoBitrate(bitrate);
        emit videoBitrateChanged();
    }
}

/// Gets video width in pixels.
auto StreamingServerController::videoWidth() const noexcept -> int {
    return m_impl->m_videoWidth;
}

/// Sets video width dynamically.
void StreamingServerController::setVideoWidth(int width) {
    if (m_impl->m_videoWidth != width) {
        m_impl->updateVideoResolution(width, m_impl->m_videoHeight);
        emit videoResolutionChanged(width, m_impl->m_videoHeight);
        emit videoWidthChanged();
    }
}

/// Gets video height in pixels.
auto StreamingServerController::videoHeight() const noexcept -> int {
    return m_impl->m_videoHeight;
}

/// Sets video height dynamically.
void StreamingServerController::setVideoHeight(int height) {
    if (m_impl->m_videoHeight != height) {
        m_impl->updateVideoResolution(m_impl->m_videoWidth, height);
        emit videoResolutionChanged(m_impl->m_videoWidth, height);
        emit videoHeightChanged();
    }
}

/// Gets video framerate in fps.
auto StreamingServerController::videoFramerate() const noexcept -> int {
    return m_impl->m_videoFrameRate;
}

/// Sets video framerate in fps dynamically.
void StreamingServerController::setVideoFramerate(int framerate) {
    if (m_impl->m_videoFrameRate != framerate) {
        m_impl->updateVideoFrameRate(framerate);
        emit videoFramerateChanged();
    }
}

/// Sets video resolution (width x height) atomically.
void StreamingServerController::setVideoResolution(int width, int height) {
    if (m_impl->m_videoWidth != width || m_impl->m_videoHeight != height) {
        m_impl->updateVideoResolution(width, height);
        emit videoResolutionChanged(width, height);
        emit videoWidthChanged();
        emit videoHeightChanged();
    }
}

/// Gets audio source type (0: Mic, 1: File).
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

/// Returns true if the currently selected audio file exists on disk.
auto StreamingServerController::audioFileExists() const noexcept -> bool {
    return fileExistsOnDisk(m_impl->m_audioFilePath);
}

/// Returns most recent validation or streaming error message.
auto StreamingServerController::lastError() const noexcept -> QString {
    return m_impl->m_lastError;
}

/// Sets audio file path (normalizes file:// URLs).
void StreamingServerController::setAudioFilePath(const QString& path) {
    const QString normalized = normalizeFilePath(path);

    if (m_impl->m_audioFilePath != normalized) {
        m_impl->m_audioFilePath = normalized;
        emit audioFilePathChanged();
    }
}

/// Gets audio codec ("Opus" or "PCMU").
auto StreamingServerController::audioCodec() const noexcept -> QString {
    return m_impl->m_audioCodec;
}

/// Sets audio codec dynamically.
void StreamingServerController::setAudioCodec(const QString& codec) {
    if (m_impl->m_audioCodec != codec) {
        m_impl->updateAudioCodec(codec);
        emit audioCodecChanged();
    }
}

/// Gets audio quality profile ("Voice" or "Music").
auto StreamingServerController::audioQuality() const noexcept -> QString {
    return m_impl->m_audioQuality;
}

/// Sets audio quality profile dynamically.
void StreamingServerController::setAudioQuality(const QString& quality) {
    if (m_impl->m_audioQuality != quality) {
        m_impl->updateAudioQuality(quality);
        emit audioQualityChanged();
    }
}

/// Gets audio bitrate in kbps.
auto StreamingServerController::audioBitrate() const noexcept -> int {
    return m_impl->m_audioBitrate;
}

/// Sets audio bitrate in kbps dynamically.
void StreamingServerController::setAudioBitrate(int bitrate) {
    if (m_impl->m_audioBitrate != bitrate) {
        m_impl->updateAudioBitrate(bitrate);
        emit audioBitrateChanged();
    }
}

/// Gets cumulative RTP packets transmitted.
auto StreamingServerController::totalPacketsSent() const noexcept -> quint64 {
    return m_impl->m_telemetry.totalVideoPacketsSent + m_impl->m_telemetry.totalAudioPacketsSent;
}

/// Gets cumulative wire bytes transmitted.
auto StreamingServerController::totalBytesSent() const noexcept -> quint64 {
    return m_impl->m_telemetry.totalVideoBytesSent + m_impl->m_telemetry.totalAudioBytesSent;
}

/// Gets combined effective outgoing bitrate in kbps.
auto StreamingServerController::currentBitrateKbps() const noexcept -> double {
    return m_impl->m_telemetry.currentBitrateKbps;
}

/// Gets video RTP packet rate in packets per second.
auto StreamingServerController::videoPacketRatePps() const noexcept -> double {
    return m_impl->m_telemetry.videoPacketRatePps;
}

/// Gets audio RTP packet rate in packets per second.
auto StreamingServerController::audioPacketRatePps() const noexcept -> double {
    return m_impl->m_telemetry.audioPacketRatePps;
}

/// Gets actual measured video output bitrate in kbps.
auto StreamingServerController::videoBitrateActualKbps() const noexcept -> double {
    return m_impl->m_telemetry.videoBitrateKbps;
}

/// Gets actual measured audio output bitrate in kbps.
auto StreamingServerController::audioBitrateActualKbps() const noexcept -> double {
    return m_impl->m_telemetry.audioBitrateKbps;
}

/// Gets server process CPU utilization percentage.
auto StreamingServerController::serverCpuPercent() const noexcept -> double {
    return m_impl->m_telemetry.serverCpuPercent;
}

/// Gets remote packet loss percentage reported via RTCP RR.
auto StreamingServerController::remoteLossPercent() const noexcept -> double {
    return m_impl->m_telemetry.remoteLossPercent;
}

/// Gets remote interarrival jitter in ms reported via video RTCP RR.
auto StreamingServerController::remoteJitterMs() const noexcept -> double {
    return m_impl->m_telemetry.remoteJitterMs;
}

/// Gets remote packet loss percentage reported via audio RTCP RR.
auto StreamingServerController::audioRemoteLossPercent() const noexcept -> double {
    return m_impl->m_telemetry.audioRemoteLossPercent;
}

/// Gets remote interarrival jitter in ms reported via audio RTCP RR.
auto StreamingServerController::audioRemoteJitterMs() const noexcept -> double {
    return m_impl->m_telemetry.audioRemoteJitterMs;
}

/// Gets round-trip time in ms computed from RTCP SR/RR.
auto StreamingServerController::roundTripTimeMs() const noexcept -> double {
    return m_impl->m_telemetry.roundTripTimeMs;
}

/// Starts streaming using all currently configured parameters.
void StreamingServerController::startStreaming() {
    m_impl->startStreaming();
}

/// Stops streaming session.
void StreamingServerController::stopStreaming() {
    m_impl->stopStreaming();
}

/// Starts CSV telemetry recording under experiments directory.
void StreamingServerController::startCsvRecording(const QString& scenarioTag) {
    m_impl->startCsvRecording(scenarioTag);
}

/// Stops CSV telemetry recording.
void StreamingServerController::stopCsvRecording() {
    m_impl->stopCsvRecording();
}

/// Populates bundled benchmark video and audio files if present on disk.
void StreamingServerController::loadDefaultBenchmarkFiles() {
    m_impl->loadDefaultFixtures();
    emit videoFilePathChanged();
    emit audioFilePathChanged();
    clearError();
}

/// Clears current UI error banner message.
void StreamingServerController::clearError() {
    if (!m_impl->m_lastError.isEmpty()) {
        m_impl->m_lastError.clear();
        emit lastErrorChanged();
    }
}

} // namespace app::gui
