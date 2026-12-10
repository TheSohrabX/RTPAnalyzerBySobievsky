#pragma once

#include <atomic>
#include <memory>

#include <QIODevice>
#include <QObject>
#include <QString>
#include <QTimer>

#include "AudioFrameCaptureStage.h"
#include "AudioRtpPayloaderStage.h"
#include "CameraIODevice.h"
#include "CsvMetricsLogger.h"
#include "DynamicAudioEncoderStage.h"
#include "DynamicVideoEncoderStage.h"
#include "FileAudioDevice.h"
#include "FileVideoDevice.h"
#include "MicrophoneIODevice.h"
#include "Pipeline.h"
#include "ProcessCpuMonitor.h"
#include "RtcpSenderSession.h"
#include "StreamerConfig.h"
#include "UdpSenderStage.h"
#include "VideoFrameCaptureStage.h"
#include "VideoRtpPayloaderStage.h"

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

    /// Checks if CSV metrics logging is currently active.
    [[nodiscard]] auto isCsvRecording() const noexcept -> bool;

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

    /// Dynamically switches video codec without closing sockets.
    void setVideoCodec(core::video::VideoCodecType codec);

    /// Dynamically updates video resolution on the fly.
    void setVideoResolution(uint32_t width, uint32_t height);

    /// Dynamically updates video framerate on the fly.
    void setVideoFrameRate(uint32_t fps);

    /// Dynamically updates audio bitrate on the fly.
    void setAudioBitrate(uint32_t kbps);

    /// Dynamically switches audio codec without closing sockets.
    void setAudioCodec(core::audio::AudioCodecType codec);

    /// Dynamically updates audio quality profile (Voice vs. Music).
    void setAudioQualityProfile(core::audio::AudioQualityProfile profile);

    /// Starts recording 1-Hz server telemetry to a CSV file.
    auto startCsvRecording(const QString& filePath) -> bool;

    /// Stops active CSV telemetry recording.
    void stopCsvRecording();

signals:
    /// Emitted when streaming status changes.
    void streamingStateChanged(bool active);

    /// Emitted when CSV recording state changes.
    void csvRecordingStateChanged(bool active);

    /// Emitted when startup or media input validation fails.
    void errorOccurred(const QString& message);

    /// Periodic telemetry report emitted every second.
    void telemetryUpdated(const StreamerTelemetry& telemetry);

private slots:
    /// Periodic statistics collection slot.
    void onTelemetryTimer();

    /// Handles incoming video RTCP Receiver Report feedback from client.
    void onRtcpFeedback(const core::network::RtcpFeedbackMetrics& feedback);

    /// Handles incoming audio RTCP Receiver Report feedback from client.
    void onAudioRtcpFeedback(const core::network::RtcpFeedbackMetrics& feedback);

private:
    /// Creates and opens video input device at capture dimensions.
    auto openVideoDevice(int captureWidth, int captureHeight) -> bool;

    /// Starts video streaming pipeline and RTCP sender session.
    auto startVideoPipeline() -> bool;

    /// Creates and opens audio input device.
    auto openAudioDevice(const core::audio::AudioFrameFormat& audioFormat) -> bool;

    /// Starts audio streaming pipeline and RTCP sender session.
    auto startAudioPipeline() -> bool;

    /// Releases video resources.
    void stopVideoPipeline();

    /// Releases audio resources.
    void stopAudioPipeline();

    /// Resets cumulative and per-second telemetry counters.
    void resetCounters();

    /// Updates video counters and RTCP SR stats from UDP send batch.
    void onVideoPacketsSent(const core::network::UdpSendSummary& summary);

    /// Updates audio counters and RTCP SR stats from UDP send batch.
    void onAudioPacketsSent(const core::network::UdpSendSummary& summary);

    /// Appends one telemetry snapshot row to CSV logger if active.
    void logTelemetryRow(const StreamerTelemetry& telemetry);

    /// Schedules a coalesced video encode step so audio and control events never starve.
    void scheduleVideoFrame();

    /// Processing iteration on incoming video frames.
    void processVideoFrame();

    /// Processing iteration on incoming audio chunks.
    void processAudioFrame();

    StreamerConfig m_config{};
    std::atomic<bool> m_isStreaming{false};
    std::atomic<bool> m_videoFramePending{false};

    std::unique_ptr<QIODevice> m_videoDevice{};
    std::shared_ptr<core::video::VideoFrameCaptureStage> m_videoCaptureStage{};
    std::shared_ptr<core::video::DynamicVideoEncoderStage> m_videoEncoder{};
    std::unique_ptr<core::network::RtcpSenderSession> m_videoRtcp{};
    core::pipeline::Pipeline<QIODevice*, core::network::UdpSendSummary> m_videoPipeline{};

    std::unique_ptr<QIODevice> m_audioDevice{};
    std::shared_ptr<core::audio::DynamicAudioEncoderStage> m_audioEncoder{};
    std::unique_ptr<core::network::RtcpSenderSession> m_audioRtcp{};
    core::pipeline::Pipeline<QIODevice*, core::network::UdpSendSummary> m_audioPipeline{};

    std::unique_ptr<QTimer> m_telemetryTimer{};
    core::utils::ProcessCpuMonitor m_cpuMonitor{};
    core::utils::CsvMetricsLogger m_csvLogger{};

    std::atomic<uint64_t> m_videoPacketsSent{0};
    std::atomic<uint64_t> m_videoBytesSent{0};
    std::atomic<uint64_t> m_videoOctetsSent{0};
    std::atomic<uint64_t> m_audioPacketsSent{0};
    std::atomic<uint64_t> m_audioBytesSent{0};
    std::atomic<uint64_t> m_audioOctetsSent{0};

    uint64_t m_lastVideoPackets{0};
    uint64_t m_lastVideoBytes{0};
    uint64_t m_lastAudioPackets{0};
    uint64_t m_lastAudioBytes{0};
    uint64_t m_telemetryTick{0};
    core::network::RtcpFeedbackMetrics m_lastFeedback{};
    core::network::RtcpFeedbackMetrics m_lastAudioFeedback{};
};

} // namespace app::server
