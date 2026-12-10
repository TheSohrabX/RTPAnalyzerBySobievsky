#include "StreamerDaemon.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

#include <QHostAddress>

namespace app::server {

namespace {

constexpr uint32_t kVideoSsrc = 0x10203040;
constexpr uint32_t kAudioSsrc = 0x50607080;
constexpr const char* kServerCsvHeader =
    "tick_s,video_codec,video_res,video_fps,target_v_kbps,actual_v_kbps,video_pps,"
    "audio_codec,target_a_kbps,actual_a_kbps,audio_pps,total_kbps,server_cpu_pct,"
    "remote_loss_pct,remote_jitter_ms,rtt_ms";

/// Computes capture dimensions balancing low CPU cost with crisp live resolution switching.
auto resolveCaptureDimensions(VideoSourceType source, int targetW, int targetH) noexcept -> std::pair<int, int> {
    if (source == VideoSourceType::Webcam) {
        return {targetW, targetH};
    }

    if (targetW >= 640 && targetH >= 480) {
        return {std::max(targetW, 1280), std::max(targetH, 720)};
    }

    return {targetW, targetH};
}

/// Normalizes destination host and verifies it is a routable unicast/multicast IP.
auto normalizeDestinationHost(const QString& rawHost) -> QString {
    const QString trimmed = rawHost.trimmed();

    if (trimmed.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("127.0.0.1");
    }

    QHostAddress parsed{};

    if (!parsed.setAddress(trimmed) || parsed.isNull() || parsed == QHostAddress::AnyIPv4 ||
        parsed == QHostAddress::Any || parsed == QHostAddress::AnyIPv6) {
        return {};
    }

    return parsed.toString();
}

} // namespace

/// Constructs streamer daemon.
StreamerDaemon::StreamerDaemon(QObject* parent) : QObject{parent} {
}

/// Destructor stops streaming and cleans up background loops.
StreamerDaemon::~StreamerDaemon() {
    stop();
}

/// Checks if currently streaming.
auto StreamerDaemon::isStreaming() const noexcept -> bool {
    return m_isStreaming.load();
}

/// Checks if CSV metrics logging is currently active.
auto StreamerDaemon::isCsvRecording() const noexcept -> bool {
    return m_csvLogger.isActive();
}

/// Sets the destination IP/host for subsequent streaming sessions.
void StreamerDaemon::setDestinationHost(QString host) noexcept {
    m_config.destinationHost = std::move(host);
}

/// Returns current configured destination host.
auto StreamerDaemon::destinationHost() const noexcept -> const QString& {
    return m_config.destinationHost;
}

/// Starts streaming with given configuration.
auto StreamerDaemon::start(const StreamerConfig& config) -> bool {
    if (m_isStreaming.load()) {
        stop();
    }

    m_config = config;
    const QString resolvedHost = normalizeDestinationHost(m_config.destinationHost);

    if (resolvedHost.isEmpty()) {
        emit errorOccurred(QStringLiteral(
                               "Invalid Destination Receiver IP '%1'. Enter the Client's IP (e.g. 192.168.x.x or "
                               "127.0.0.1), not 0.0.0.0.")
                               .arg(m_config.destinationHost));

        return false;
    }

    m_config.destinationHost = resolvedHost;
    resetCounters();

    if (!startVideoPipeline()) {
        const QString msg = (m_config.videoSource == VideoSourceType::File)
                                ? QStringLiteral("Video file could not be opened. Select a valid .mp4/.mkv file.")
                                : QStringLiteral("Webcam device could not be opened.");

        emit errorOccurred(msg);
        stop();
        return false;
    }

    if (!startAudioPipeline()) {
        const QString msg = (m_config.audioSource == AudioSourceType::File)
                                ? QStringLiteral("Audio file could not be opened. Select a valid .wav/.mp3 file.")
                                : QStringLiteral("Microphone device could not be opened.");

        emit errorOccurred(msg);
        stop();
        return false;
    }

    m_telemetryTimer = std::make_unique<QTimer>(this);
    connect(m_telemetryTimer.get(), &QTimer::timeout, this, &StreamerDaemon::onTelemetryTimer);
    m_telemetryTimer->start(1000);
    m_isStreaming.store(true);
    emit streamingStateChanged(true);
    return true;
}

/// Stops active streaming session.
void StreamerDaemon::stop() {
    if (!m_isStreaming.load() && !m_videoDevice && !m_audioDevice) {
        return;
    }

    m_isStreaming.store(false);

    if (m_telemetryTimer) {
        m_telemetryTimer->stop();
        m_telemetryTimer.reset();
    }

    stopVideoPipeline();
    stopAudioPipeline();
    emit streamingStateChanged(false);
}

/// Resets cumulative and per-second telemetry counters.
void StreamerDaemon::resetCounters() {
    m_videoPacketsSent = 0;
    m_videoBytesSent = 0;
    m_videoOctetsSent = 0;
    m_audioPacketsSent = 0;
    m_audioBytesSent = 0;
    m_audioOctetsSent = 0;
    m_lastVideoPackets = 0;
    m_lastVideoBytes = 0;
    m_lastAudioPackets = 0;
    m_lastAudioBytes = 0;
    m_telemetryTick = 0;
    m_lastFeedback = {};
    m_lastAudioFeedback = {};
    m_cpuMonitor.reset();
}

/// Creates and opens video input device at capture dimensions.
auto StreamerDaemon::openVideoDevice(int captureWidth, int captureHeight) -> bool {
    const int captureFps = std::max(m_config.videoFps, 30);

    if (m_config.videoSource == VideoSourceType::Webcam) {
        const core::video::CameraDeviceConfig camCfg{captureWidth, captureHeight, captureFps};
        m_videoDevice = std::make_unique<core::video::CameraIODevice>(camCfg);
    } else {
        const core::video::FileVideoConfig fileCfg{m_config.videoFilePath, captureWidth, captureHeight, captureFps,
                                                   true};

        m_videoDevice = std::make_unique<core::video::FileVideoDevice>(fileCfg);
    }

    return m_videoDevice->open(QIODevice::ReadOnly);
}

/// Starts video streaming pipeline and RTCP sender session.
auto StreamerDaemon::startVideoPipeline() -> bool {
    const auto [capW, capH] = resolveCaptureDimensions(m_config.videoSource, m_config.videoWidth, m_config.videoHeight);

    if (!openVideoDevice(capW, capH)) {
        return false;
    }

    const core::video::VideoCaptureConfig capCfg{
        .format = {static_cast<uint32_t>(capW), static_cast<uint32_t>(capH), 30, core::video::PixelFormat::Rgb24},
        .expectedFrameBytes = static_cast<size_t>(capW) * static_cast<size_t>(capH) * 3
    };

    const core::video::VideoEncoderConfig encCfg{
        .codec = m_config.videoCodec,
        .inputWidth = static_cast<uint32_t>(capW),
        .inputHeight = static_cast<uint32_t>(capH),
        .width = static_cast<uint32_t>(m_config.videoWidth),
        .height = static_cast<uint32_t>(m_config.videoHeight),
        .frameRate = static_cast<uint32_t>(m_config.videoFps),
        .bitrateKbps = m_config.videoBitrateKbps
    };

    m_videoCaptureStage = std::make_shared<core::video::VideoFrameCaptureStage>(capCfg);
    m_videoEncoder = std::make_shared<core::video::DynamicVideoEncoderStage>(encCfg);
    const core::network::VideoRtpConfig rtpCfg{96, 97, kVideoSsrc};
    const core::network::UdpTransportConfig udpCfg{m_config.destinationHost.toStdString(), m_config.videoPort};

    m_videoPipeline = core::pipeline::makePipeline<QIODevice*, core::video::RawVideoFrame>(m_videoCaptureStage)
                          .then<core::video::EncodedVideoPacket>(m_videoEncoder)
                          .then<std::vector<core::network::RtpPacket>>(core::network::VideoRtpPayloaderStage{rtpCfg})
                          .then<core::network::UdpSendSummary>(core::network::UdpSenderStage{udpCfg});

    m_videoPipeline.setOutputListener([this](const core::network::UdpSendSummary& s) { onVideoPacketsSent(s); });
    const core::network::RtcpSenderConfig rtcpCfg{kVideoSsrc, m_config.destinationHost, m_config.videoRtcpPort, 1000,
                                                  90000};

    m_videoRtcp = std::make_unique<core::network::RtcpSenderSession>(rtcpCfg);
    connect(m_videoRtcp.get(), &core::network::RtcpSenderSession::feedbackReceived, this,
            &StreamerDaemon::onRtcpFeedback);

    m_videoRtcp->start();
    m_videoFramePending.store(false);

    connect(m_videoDevice.get(), &QIODevice::readyRead, this, &StreamerDaemon::scheduleVideoFrame,
            Qt::DirectConnection);

    return true;
}

/// Creates and opens audio input device.
auto StreamerDaemon::openAudioDevice(const core::audio::AudioFrameFormat& audioFormat) -> bool {
    if (m_config.audioSource == AudioSourceType::Microphone) {
        m_audioDevice = std::make_unique<core::audio::MicrophoneIODevice>(audioFormat);
    } else {
        const core::audio::FileAudioConfig fileCfg{m_config.audioFilePath, audioFormat, true};
        m_audioDevice = std::make_unique<core::audio::FileAudioDevice>(fileCfg);
    }

    return m_audioDevice->open(QIODevice::ReadOnly);
}

/// Starts audio streaming pipeline and RTCP sender session.
auto StreamerDaemon::startAudioPipeline() -> bool {
    const core::audio::AudioFrameFormat fmt{m_config.audioSampleRate, m_config.audioChannels, 20,
                                            core::audio::AudioSampleFormat::S16Le};

    if (!openAudioDevice(fmt)) {
        return false;
    }

    const core::audio::AudioEncoderConfig encCfg{m_config.audioCodec, m_config.audioSampleRate, m_config.audioChannels,
                                                 m_config.audioBitrateKbps, m_config.audioQuality};

    m_audioEncoder = std::make_shared<core::audio::DynamicAudioEncoderStage>(encCfg);
    const core::network::AudioRtpConfig rtpCfg{98, 0, kAudioSsrc};
    const core::network::UdpTransportConfig udpCfg{m_config.destinationHost.toStdString(), m_config.audioPort};

    m_audioPipeline = core::pipeline::makePipeline<QIODevice*, core::audio::RawAudioFrame>(
                          core::audio::AudioFrameCaptureStage{fmt})
                          .then<core::audio::EncodedAudioPacket>(m_audioEncoder)
                          .then<std::vector<core::network::RtpPacket>>(core::network::AudioRtpPayloaderStage{rtpCfg})
                          .then<core::network::UdpSendSummary>(core::network::UdpSenderStage{udpCfg});

    m_audioPipeline.setOutputListener([this](const core::network::UdpSendSummary& s) { onAudioPacketsSent(s); });
    const uint32_t clk = (m_config.audioCodec == core::audio::AudioCodecType::Pcmu) ? 8000U : 48000U;
    const core::network::RtcpSenderConfig rtcpCfg{kAudioSsrc, m_config.destinationHost, m_config.audioRtcpPort, 1000,
                                                  clk};

    m_audioRtcp = std::make_unique<core::network::RtcpSenderSession>(rtcpCfg);

    connect(m_audioRtcp.get(), &core::network::RtcpSenderSession::feedbackReceived, this,
            &StreamerDaemon::onAudioRtcpFeedback);

    m_audioRtcp->start();
    connect(m_audioDevice.get(), &QIODevice::readyRead, this, &StreamerDaemon::processAudioFrame);
    return true;
}

/// Updates video counters and RTCP SR stats from UDP send batch.
void StreamerDaemon::onVideoPacketsSent(const core::network::UdpSendSummary& summary) {
    const uint64_t pkts = m_videoPacketsSent.fetch_add(summary.packetCount) + summary.packetCount;
    m_videoBytesSent.fetch_add(summary.totalWireBytes);
    const uint64_t octets = m_videoOctetsSent.fetch_add(summary.totalPayloadOctets) + summary.totalPayloadOctets;

    if (m_videoRtcp) {
        m_videoRtcp->updateStreamStats(summary.lastRtpTimestamp, static_cast<uint32_t>(pkts),
                                       static_cast<uint32_t>(octets));
    }
}

/// Updates audio counters and RTCP SR stats from UDP send batch.
void StreamerDaemon::onAudioPacketsSent(const core::network::UdpSendSummary& summary) {
    const uint64_t pkts = m_audioPacketsSent.fetch_add(summary.packetCount) + summary.packetCount;
    m_audioBytesSent.fetch_add(summary.totalWireBytes);
    const uint64_t octets = m_audioOctetsSent.fetch_add(summary.totalPayloadOctets) + summary.totalPayloadOctets;

    if (m_audioRtcp) {
        m_audioRtcp->updateStreamStats(summary.lastRtpTimestamp, static_cast<uint32_t>(pkts),
                                       static_cast<uint32_t>(octets));
    }
}

/// Handles incoming video RTCP Receiver Report feedback from client.
void StreamerDaemon::onRtcpFeedback(const core::network::RtcpFeedbackMetrics& feedback) {
    m_lastFeedback = feedback;
}

/// Handles incoming audio RTCP Receiver Report feedback from client.
void StreamerDaemon::onAudioRtcpFeedback(const core::network::RtcpFeedbackMetrics& feedback) {
    m_lastAudioFeedback = feedback;
}

/// Releases video resources.
void StreamerDaemon::stopVideoPipeline() {
    if (m_videoRtcp) {
        m_videoRtcp->stop();
        m_videoRtcp.reset();
    }

    if (m_videoDevice) {
        m_videoDevice->disconnect(this);
        m_videoDevice->close();
        m_videoDevice.reset();
    }

    m_videoFramePending.store(false);
    m_videoCaptureStage.reset();
    m_videoEncoder.reset();
}

/// Releases audio resources.
void StreamerDaemon::stopAudioPipeline() {
    if (m_audioRtcp) {
        m_audioRtcp->stop();
        m_audioRtcp.reset();
    }

    if (m_audioDevice) {
        m_audioDevice->disconnect(this);
        m_audioDevice->close();
        m_audioDevice.reset();
    }

    m_audioEncoder.reset();
}

/// Schedules a coalesced video encode step so audio and control events never starve.
void StreamerDaemon::scheduleVideoFrame() {
    if (!m_videoFramePending.exchange(true)) {
        QMetaObject::invokeMethod(this, &StreamerDaemon::processVideoFrame, Qt::QueuedConnection);
    }
}

/// Processing iteration on incoming video frames.
void StreamerDaemon::processVideoFrame() {
    m_videoFramePending.store(false);

    if (m_videoDevice && m_videoDevice->isOpen()) {
        m_videoPipeline.process(m_videoDevice.get());
    }
}

/// Processing iteration on incoming audio chunks.
void StreamerDaemon::processAudioFrame() {
    const auto neededBytes = static_cast<qint64>((m_config.audioSampleRate * m_config.audioChannels * 2 * 20) / 1000);

    while (m_audioDevice && m_audioDevice->isOpen() && m_audioDevice->bytesAvailable() >= neededBytes) {
        m_audioPipeline.process(m_audioDevice.get());
    }
}

/// Dynamically updates video bitrate on the fly.
void StreamerDaemon::setVideoBitrate(uint32_t kbps) {
    m_config.videoBitrateKbps = kbps;

    if (m_videoEncoder) {
        m_videoEncoder->setBitrate(kbps);
    }
}

/// Dynamically switches video codec without closing sockets.
void StreamerDaemon::setVideoCodec(core::video::VideoCodecType codec) {
    m_config.videoCodec = codec;

    if (m_videoEncoder) {
        m_videoEncoder->switchCodec(codec);
    }
}

/// Dynamically updates video resolution on the fly.
void StreamerDaemon::setVideoResolution(uint32_t width, uint32_t height) {
    m_config.videoWidth = static_cast<int>(width);
    m_config.videoHeight = static_cast<int>(height);

    if (m_config.videoSource == VideoSourceType::Webcam && m_videoDevice && m_videoCaptureStage) {
        auto* cam = static_cast<core::video::CameraIODevice*>(m_videoDevice.get());
        cam->setResolution(static_cast<int>(width), static_cast<int>(height));
        m_videoCaptureStage->updateFormat({width, height, 30, core::video::PixelFormat::Rgb24});
    }

    if (m_videoEncoder) {
        m_videoEncoder->setResolution(width, height);
    }
}

/// Dynamically updates video framerate on the fly.
void StreamerDaemon::setVideoFrameRate(uint32_t fps) {
    m_config.videoFps = static_cast<int>(fps);

    if (m_videoEncoder) {
        m_videoEncoder->setFrameRate(fps);
    }
}

/// Dynamically updates audio bitrate on the fly.
void StreamerDaemon::setAudioBitrate(uint32_t kbps) {
    m_config.audioBitrateKbps = kbps;

    if (m_audioEncoder) {
        m_audioEncoder->setBitrate(kbps);
    }
}

/// Dynamically switches audio codec without closing sockets.
void StreamerDaemon::setAudioCodec(core::audio::AudioCodecType codec) {
    m_config.audioCodec = codec;

    if (m_audioEncoder) {
        m_audioEncoder->switchCodec(codec);
    }

    if (m_audioRtcp) {
        m_audioRtcp->setClockRate((codec == core::audio::AudioCodecType::Pcmu) ? 8000U : 48000U);
    }
}

/// Dynamically updates audio quality profile (Voice vs. Music).
void StreamerDaemon::setAudioQualityProfile(core::audio::AudioQualityProfile profile) {
    m_config.audioQuality = profile;

    if (m_audioEncoder) {
        m_audioEncoder->setQualityProfile(profile);
    }
}

/// Starts recording 1-Hz server telemetry to a CSV file.
auto StreamerDaemon::startCsvRecording(const QString& filePath) -> bool {
    const bool ok = m_csvLogger.start(filePath.toStdString(), kServerCsvHeader);
    emit csvRecordingStateChanged(ok);
    return ok;
}

/// Stops active CSV telemetry recording.
void StreamerDaemon::stopCsvRecording() {
    m_csvLogger.stop();
    emit csvRecordingStateChanged(false);
}

/// Periodic statistics collection slot.
void StreamerDaemon::onTelemetryTimer() {
    const uint64_t vPkts = m_videoPacketsSent.load();
    const uint64_t vBytes = m_videoBytesSent.load();
    const uint64_t aPkts = m_audioPacketsSent.load();
    const uint64_t aBytes = m_audioBytesSent.load();

    const double vKbps = static_cast<double>((vBytes - m_lastVideoBytes) * 8) / 1000.0;
    const double aKbps = static_cast<double>((aBytes - m_lastAudioBytes) * 8) / 1000.0;

    const StreamerTelemetry telemetry{
        .totalVideoPacketsSent = vPkts,
        .totalVideoBytesSent = vBytes,
        .totalAudioPacketsSent = aPkts,
        .totalAudioBytesSent = aBytes,
        .videoPacketRatePps = static_cast<double>(vPkts - m_lastVideoPackets),
        .audioPacketRatePps = static_cast<double>(aPkts - m_lastAudioPackets),
        .videoBitrateKbps = vKbps,
        .audioBitrateKbps = aKbps,
        .currentBitrateKbps = vKbps + aKbps,
        .serverCpuPercent = m_cpuMonitor.sampleCpuPercent(),
        .remoteLossPercent = m_lastFeedback.fractionLostPercent,
        .remoteJitterMs = m_lastFeedback.interarrivalJitterMs,
        .audioRemoteLossPercent = m_lastAudioFeedback.fractionLostPercent,
        .audioRemoteJitterMs = m_lastAudioFeedback.interarrivalJitterMs,
        .roundTripTimeMs = m_lastFeedback.roundTripTimeMs
    };

    m_lastVideoPackets = vPkts;
    m_lastVideoBytes = vBytes;
    m_lastAudioPackets = aPkts;
    m_lastAudioBytes = aBytes;
    ++m_telemetryTick;
    logTelemetryRow(telemetry);
    emit telemetryUpdated(telemetry);
}

/// Appends one telemetry snapshot row to CSV logger if active.
void StreamerDaemon::logTelemetryRow(const StreamerTelemetry& t) {
    if (!m_csvLogger.isActive()) {
        return;
    }

    const char* vCodec = (m_config.videoCodec == core::video::VideoCodecType::VP8) ? "VP8" : "H264";
    const char* aCodec = (m_config.audioCodec == core::audio::AudioCodecType::Pcmu) ? "PCMU" : "Opus";
    std::ostringstream oss;

    oss << std::fixed << std::setprecision(2) << m_telemetryTick << ',' << vCodec << ',' << m_config.videoWidth << 'x'
        << m_config.videoHeight << ',' << m_config.videoFps << ',' << m_config.videoBitrateKbps << ','
        << t.videoBitrateKbps << ',' << t.videoPacketRatePps << ',' << aCodec << ',' << m_config.audioBitrateKbps << ','
        << t.audioBitrateKbps << ',' << t.audioPacketRatePps << ',' << t.currentBitrateKbps << ','
        << t.serverCpuPercent << ',' << t.remoteLossPercent << ',' << t.remoteJitterMs << ',' << t.roundTripTimeMs;

    m_csvLogger.writeRow(oss.str());
}

} // namespace app::server
