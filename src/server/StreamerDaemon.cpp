#include "StreamerDaemon.h"

namespace app::server {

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

    if (!startVideoPipeline()) {
        stop();
        return false;
    }

    if (!startAudioPipeline()) {
        stop();
        return false;
    }

    m_videoPacketsSent = 0;
    m_videoBytesSent = 0;
    m_audioPacketsSent = 0;
    m_audioBytesSent = 0;
    m_lastTotalBytes = 0;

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

/// Starts video streaming pipeline.
auto StreamerDaemon::startVideoPipeline() -> bool {
    if(m_config.videoSource == VideoSourceType::Webcam)
    {
        core::video::CameraDeviceConfig camConfig{
            .width = m_config.videoWidth,
            .height = m_config.videoHeight,
            .frameRate = m_config.videoFps
        };

        m_videoDevice =
          std::make_unique<core::video::CameraIODevice>(camConfig);
    }
    else
    {
        (void)(m_config.videoSource == VideoSourceType::Webcam);

        core::video::FileVideoConfig fileConfig{
            .filePath = m_config.videoFilePath,
            .width = m_config.videoWidth,
            .height = m_config.videoHeight,
            .frameRate = m_config.videoFps,
            .loop = true
        };

        m_videoDevice =
          std::make_unique<core::video::FileVideoDevice>(fileConfig);
    }

    if(!m_videoDevice->open(QIODevice::ReadOnly))
    {
        return false;
    }

    core::video::VideoCaptureConfig captureConfig{
        .format = core::video::VideoFrameFormat{
            .width = static_cast<uint32_t>(m_config.videoWidth),
            .height = static_cast<uint32_t>(m_config.videoHeight),
            .frameRate = static_cast<uint32_t>(m_config.videoFps),
            .pixelFormat = core::video::PixelFormat::Rgb24
        },
        .expectedFrameBytes = static_cast<size_t>(m_config.videoWidth) * m_config.videoHeight * 3
    };

    core::video::VideoEncoderConfig encoderConfig{
        .codec = m_config.videoCodec,
        .width = static_cast<uint32_t>(m_config.videoWidth),
        .height = static_cast<uint32_t>(m_config.videoHeight),
        .frameRate = static_cast<uint32_t>(m_config.videoFps),
        .bitrateKbps = m_config.videoBitrateKbps
    };
    m_videoEncoder = std::make_shared<core::video::DynamicVideoEncoderStage>(encoderConfig);

    core::network::VideoRtpConfig rtpConfig{
        .payloadTypeH264 = 96,
        .payloadTypeVp8 = 97,
        .ssrc = 0x10203040
    };

    core::network::UdpTransportConfig udpConfig{
        .destinationIp = m_config.destinationHost.toStdString(),
        .destinationPort = m_config.videoPort
    };

    // Construct the video Pipeline using .then()
    m_videoPipeline = core::pipeline::makePipeline<QIODevice*, core::video::RawVideoFrame>(
                          core::video::VideoFrameCaptureStage{captureConfig})
                      .then<core::video::EncodedVideoPacket>(m_videoEncoder)
                      .then<std::vector<core::network::RtpPacket>>(
                          core::network::VideoRtpPayloaderStage{rtpConfig})
                      .then<size_t>(core::network::UdpSenderStage{udpConfig});

    m_videoPipeline.setOutputListener([this](const size_t& bytesSent) {
        m_videoBytesSent += bytesSent;
        ++m_videoPacketsSent;

        if (m_videoRtcp) {
            const auto now = std::chrono::steady_clock::now().time_since_epoch();
            const auto ptsUs = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
            const auto rtpTs = static_cast<uint32_t>((ptsUs * 90) / 1000);

            m_videoRtcp->updateStreamStats(rtpTs,
                                           static_cast<uint32_t>(m_videoPacketsSent.load()),
                                           static_cast<uint32_t>(m_videoBytesSent.load()));
        }
    });

    core::network::RtcpSenderConfig rtcpConfig{
        .ssrc = 0x10203040,
        .destinationHost = m_config.destinationHost,
        .destinationPort = m_config.videoRtcpPort,
        .intervalMs = 1000
    };

    m_videoRtcp =
      std::make_unique<core::network::RtcpSenderSession>(rtcpConfig);
    m_videoRtcp->start();

    connect(m_videoDevice.get(), &QIODevice::readyRead, this, &StreamerDaemon::processVideoFrame);

    return true;
}

/// Starts audio streaming pipeline.
auto StreamerDaemon::startAudioPipeline() -> bool {
    core::audio::AudioFrameFormat audioFormat{
        .sampleRate = m_config.audioSampleRate,
        .channelCount = m_config.audioChannels,
        .frameDurationMs = 20,
        .sampleFormat = core::audio::AudioSampleFormat::S16Le
    };

    if (m_config.audioSource == AudioSourceType::Microphone) {
        m_audioDevice = std::make_unique<core::audio::MicrophoneIODevice>(audioFormat);
    } else {
        core::audio::FileAudioConfig fileConfig{
            .filePath = m_config.audioFilePath,
            .format = audioFormat,
            .loop = true
        };
        m_audioDevice = std::make_unique<core::audio::FileAudioDevice>(fileConfig);
    }

    if (!m_audioDevice->open(QIODevice::ReadOnly)) {
        return false;
    }

    core::audio::AudioEncoderConfig encoderConfig{
        .codec = m_config.audioCodec,
        .sampleRate = m_config.audioSampleRate,
        .channelCount = m_config.audioChannels,
        .bitrateKbps = m_config.audioBitrateKbps
    };
    m_audioEncoder = std::make_shared<core::audio::DynamicAudioEncoderStage>(encoderConfig);

    core::network::AudioRtpConfig rtpConfig{
        .payloadTypeOpus = 98,
        .payloadTypePcmu = 0,
        .ssrc = 0x50607080
    };

    core::network::UdpTransportConfig udpConfig{
        .destinationIp = m_config.destinationHost.toStdString(),
        .destinationPort = m_config.audioPort
    };

    // Construct the audio Pipeline using .then()
    m_audioPipeline = core::pipeline::makePipeline<QIODevice*, core::audio::RawAudioFrame>(
                          core::audio::AudioFrameCaptureStage{audioFormat})
                      .then<core::audio::EncodedAudioPacket>(m_audioEncoder)
                      .then<std::vector<core::network::RtpPacket>>(
                          core::network::AudioRtpPayloaderStage{rtpConfig})
                      .then<size_t>(core::network::UdpSenderStage{udpConfig});

    m_audioPipeline.setOutputListener([this](const size_t& bytesSent) {
        m_audioBytesSent += bytesSent;
        ++m_audioPacketsSent;

        if (m_audioRtcp) {
            const auto now = std::chrono::steady_clock::now().time_since_epoch();
            const auto ptsUs = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
            const uint32_t clockRate = (m_config.audioCodec == core::audio::AudioCodecType::Pcmu) ? 8000 : 48000;
            const auto rtpTs = static_cast<uint32_t>((ptsUs * clockRate) / 1000000);

            m_audioRtcp->updateStreamStats(rtpTs,
                                           static_cast<uint32_t>(m_audioPacketsSent.load()),
                                           static_cast<uint32_t>(m_audioBytesSent.load()));
        }
    });

    core::network::RtcpSenderConfig rtcpConfig{
        .ssrc = 0x50607080,
        .destinationHost = m_config.destinationHost,
        .destinationPort = m_config.audioRtcpPort,
        .intervalMs = 1000
    };
    m_audioRtcp = std::make_unique<core::network::RtcpSenderSession>(rtcpConfig);
    m_audioRtcp->start();

    connect(m_audioDevice.get(), &QIODevice::readyRead, this, &StreamerDaemon::processAudioFrame);

    return true;
}

/// Releases video resources.
void StreamerDaemon::stopVideoPipeline() {
    if (m_videoRtcp) {
        m_videoRtcp->stop();
        m_videoRtcp.reset();
    }

    if (m_videoDevice) {
        m_videoDevice->close();
        m_videoDevice.reset();
    }

    m_videoEncoder.reset();
}

/// Releases audio resources.
void StreamerDaemon::stopAudioPipeline() {
    if (m_audioRtcp) {
        m_audioRtcp->stop();
        m_audioRtcp.reset();
    }

    if (m_audioDevice) {
        m_audioDevice->close();
        m_audioDevice.reset();
    }

    m_audioEncoder.reset();
}

/// Processing iteration on incoming video frames using the composite Pipeline.
void StreamerDaemon::processVideoFrame() {
    if (m_videoDevice && m_videoDevice->isOpen()) {
        m_videoPipeline.process(m_videoDevice.get());
    }
}

/// Processing iteration on incoming audio chunks using the composite Pipeline.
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

/// Dynamically switches video codec.
void StreamerDaemon::setVideoCodec(core::video::VideoCodecType codec) {
    m_config.videoCodec = codec;

    if (m_videoEncoder) {
        m_videoEncoder->switchCodec(codec);
    }
}

void
StreamerDaemon::setVideoResolution(uint32_t width, uint32_t height)
{
    m_config.videoWidth  = width;
    m_config.videoHeight = height;

    if(m_videoEncoder)
    {
        m_videoEncoder->setResolution(width, height);
    }
}

void
StreamerDaemon::setVideoFrameRate(uint32_t fps)
{
    m_config.videoFps = fps;

    if(m_videoEncoder)
    {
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

/// Dynamically switches audio codec.
void StreamerDaemon::setAudioCodec(core::audio::AudioCodecType codec) {
    m_config.audioCodec = codec;

    if (m_audioEncoder) {
        m_audioEncoder->switchCodec(codec);
    }
}

/// Periodic statistics collection slot.
void StreamerDaemon::onTelemetryTimer() {
    const uint64_t currentTotalBytes = m_videoBytesSent.load() + m_audioBytesSent.load();
    const uint64_t deltaBytes = (currentTotalBytes >= m_lastTotalBytes) ? (currentTotalBytes - m_lastTotalBytes) : 0;
    m_lastTotalBytes = currentTotalBytes;

    const double currentKbps = static_cast<double>(deltaBytes * 8) / 1000.0;

    StreamerTelemetry telemetry{
        .totalVideoPacketsSent = m_videoPacketsSent.load(),
        .totalVideoBytesSent = m_videoBytesSent.load(),
        .totalAudioPacketsSent = m_audioPacketsSent.load(),
        .totalAudioBytesSent = m_audioBytesSent.load(),
        .currentBitrateKbps = currentKbps
    };

    emit telemetryUpdated(telemetry);
}

} // namespace app::server
