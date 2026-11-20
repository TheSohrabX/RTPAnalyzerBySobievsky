#pragma once

#include <atomic>
#include <memory>

#include <QIODevice>
#include <QObject>
#include <QTimer>

#include "AudioFrameCaptureStage.h"
#include "CameraIODevice.h"
#include "DynamicAudioEncoderStage.h"
#include "DynamicVideoEncoderStage.h"
#include "FileAudioDevice.h"
#include "FileVideoDevice.h"
#include "MicrophoneIODevice.h"
#include "Pipeline.h"
#include "RtcpSenderSession.h"
#include "StreamerConfig.h"
#include "UdpSenderStage.h"
#include "VideoFrameCaptureStage.h"
#include "VideoRtpPayloaderStage.h"
#include "AudioRtpPayloaderStage.h"

namespace app::server {

/// Background streamer daemon orchestrating video, audio, and RTCP pipelines.
class StreamerDaemon : public QObject {
    Q_OBJECT

public:
    /// Constructs streamer daemon.
    explicit StreamerDaemon(QObject* parent = nullptr);

    /// Destructor stops streaming and cleans up background loops.
    ~StreamerDaemon() override;

    /// Checks if currently streaming.
    [[nodiscard]] auto isStreaming() const noexcept -> bool;

    /// Sets the destination IP/host for subsequent streaming sessions.
    void setDestinationHost(QString host) noexcept;

    /// Returns current configured destination host.
    [[nodiscard]] auto destinationHost() const noexcept -> const QString&;

public slots:
    /// Starts streaming with given configuration.
    auto start(const StreamerConfig& config) -> bool;

    /// Stops active streaming session.
    void stop();

    /// Dynamically updates video bitrate on the fly.
    void setVideoBitrate(uint32_t kbps);

    /// Dynamically switches video codec.
    void setVideoCodec(core::video::VideoCodecType codec);

    /// Dynamically updates video resolution on the fly.
    void setVideoResolution(uint32_t width, uint32_t height);

    /// Dynamically updates video framerate on the fly.
    void setVideoFrameRate(uint32_t fps);

    /// Dynamically updates audio bitrate on the fly.
    void setAudioBitrate(uint32_t kbps);

    /// Dynamically switches audio codec.
    void setAudioCodec(core::audio::AudioCodecType codec);

signals:
    /// Emitted when streaming status changes.
    void streamingStateChanged(bool active);

    /// Periodic telemetry report emitted every second.
    void telemetryUpdated(const StreamerTelemetry& telemetry);

private slots:
    /// Periodic statistics collection slot.
    void onTelemetryTimer();

private:
    /// Starts video streaming pipeline.
    auto startVideoPipeline() -> bool;

    /// Starts audio streaming pipeline.
    auto startAudioPipeline() -> bool;

    /// Releases video resources.
    void stopVideoPipeline();

    /// Releases audio resources.
    void stopAudioPipeline();

    /// Processing iteration on incoming video frames.
    void processVideoFrame();

    /// Processing iteration on incoming audio chunks.
    void processAudioFrame();

    StreamerConfig m_config{};
    std::atomic<bool> m_isStreaming{false};

    // Video pipeline components
    std::unique_ptr<QIODevice> m_videoDevice{};
    std::shared_ptr<core::video::DynamicVideoEncoderStage> m_videoEncoder{};
    std::unique_ptr<core::network::RtcpSenderSession> m_videoRtcp{};
    core::pipeline::Pipeline<QIODevice*, size_t> m_videoPipeline{};

    // Audio pipeline components
    std::unique_ptr<QIODevice> m_audioDevice{};
    std::shared_ptr<core::audio::DynamicAudioEncoderStage> m_audioEncoder{};
    std::unique_ptr<core::network::RtcpSenderSession> m_audioRtcp{};
    core::pipeline::Pipeline<QIODevice*, size_t> m_audioPipeline{};

    std::unique_ptr<QTimer> m_telemetryTimer{};
    std::atomic<uint64_t> m_videoPacketsSent{0};
    std::atomic<uint64_t> m_videoBytesSent{0};
    std::atomic<uint64_t> m_audioPacketsSent{0};
    std::atomic<uint64_t> m_audioBytesSent{0};
    uint64_t m_lastTotalBytes{0};
};

} // namespace app::server
