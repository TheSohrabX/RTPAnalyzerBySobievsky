#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVideoFrame>

#include "AudioOutputPlayer.h"
#include "ClientConfig.h"
#include "CsvMetricsLogger.h"
#include "DynamicAudioDecoderStage.h"
#include "DynamicVideoDecoderStage.h"
#include "JitterBufferStage.h"
#include "ProcessCpuMonitor.h"
#include "RtcpReceiverSession.h"
#include "RtpStatsTracker.h"
#include "UdpReceiverStage.h"

namespace app::client {

/// Background client daemon running independent RTP/RTCP, jitter buffer, and decoder loops.
class ClientDaemon : public QObject {
    Q_OBJECT

public:
    /// Constructs client daemon.
    explicit ClientDaemon(QObject* parent = nullptr);

    /// Destructor stops all listening sockets and playback pipelines.
    ~ClientDaemon() override;

    /// Returns true when actively listening for RTP/RTCP streams.
    [[nodiscard]] auto isListening() const noexcept -> bool;

    /// Returns true when 1-Hz CSV metrics logging is active.
    [[nodiscard]] auto isCsvRecording() const noexcept -> bool;

public slots:
    /// Starts UDP RTP/RTCP reception, jitter buffers, decoders, and audio output.
    auto start(const ClientConfig& config) -> bool;

    /// Stops reception and releases sockets and decoders.
    void stop();

    /// Resizes client jitter buffer depth dynamically at runtime (20..500 ms).
    void setJitterBufferMs(uint32_t latencyMs);

    /// Toggles stale-packet buffer flush upon payload-type codec change.
    void setFlushOnCodecSwitch(bool enabled);

    /// Updates audio playback volume [0.0, 1.0].
    void setAudioVolume(float volume);

    /// Toggles audio output mute state.
    void setAudioMuted(bool muted);

    /// Starts recording 1-Hz client metrics to a CSV file.
    auto startCsvRecording(const QString& filePath) -> bool;

    /// Stops active CSV recording.
    void stopCsvRecording();

signals:
    /// Emitted when listening state changes.
    void listeningStateChanged(bool active);

    /// Emitted when CSV recording state changes.
    void csvRecordingStateChanged(bool active);

    /// Emitted whenever a decoded video frame is ready for QVideoSink rendering.
    void videoFrameReady(const QVideoFrame& frame);

    /// Emitted every second with all 10 ACN1 evaluation metrics.
    void telemetryUpdated(const ClientTelemetry& telemetry);

    /// Emitted on codec switches, resolution changes, and RTCP milestones.
    void eventLogged(const QString& entry);

    /// Emitted when startup validation or UDP socket binding fails.
    void errorOccurred(const QString& message);

private slots:
    /// Processes an incoming video RTP packet into stats tracker and jitter buffer.
    void onVideoRtpReceived(const core::network::RtpPacket& packet, size_t wireBytes, uint64_t arrivalUs);

    /// Processes an incoming audio RTP packet into stats tracker and jitter buffer.
    void onAudioRtpReceived(const core::network::RtpPacket& packet, size_t wireBytes, uint64_t arrivalUs);

    /// Drains ready video and audio packets from jitter buffers at 5 ms cadence.
    void onPlayoutTick();

    /// Sends periodic RTCP Receiver Reports (RR) for both video and audio streams.
    void onRtcpReportTick();

    /// Collects 1-Hz telemetry snapshot, updates CSV, and notifies UI.
    void onTelemetryTick();

private:
    /// Initializes video and audio UDP sockets, RTCP sessions, buffers, and decoders.
    auto initializeMediaSessions() -> bool;

    /// Initializes playout, RTCP RR, and telemetry periodic timers.
    void startTimers();

    /// Decodes one ready video RTP packet and emits QVideoFrame if complete.
    void decodeVideoPacket(core::network::RtpPacket packet, uint64_t nowUs);

    /// Decodes one ready audio RTP packet and writes PCM to AudioOutputPlayer.
    void decodeAudioPacket(core::network::RtpPacket packet);

    /// Converts RGBA RawVideoFrame into a Qt6 QVideoFrame.
    [[nodiscard]] static auto buildQVideoFrame(const core::video::RawVideoFrame& raw) -> QVideoFrame;

    /// Appends one telemetry row to active CSV logger.
    void logTelemetryRow(const ClientTelemetry& telemetry);

    /// Formats and emits a timestamped diagnostic event message.
    void emitEvent(const QString& message);

    /// Returns monotonic steady-clock timestamp in microseconds.
    [[nodiscard]] static auto currentSteadyUs() noexcept -> uint64_t;

    ClientConfig m_config{};
    std::atomic<bool> m_isListening{false};

    std::unique_ptr<core::network::UdpReceiverStage> m_videoReceiver{};
    std::unique_ptr<core::network::UdpReceiverStage> m_audioReceiver{};
    std::unique_ptr<core::network::RtcpReceiverSession> m_videoRtcp{};
    std::unique_ptr<core::network::RtcpReceiverSession> m_audioRtcp{};

    core::network::RtpStatsTracker m_videoStats{90000};
    core::network::RtpStatsTracker m_audioStats{48000};
    std::unique_ptr<core::network::JitterBufferStage> m_videoBuffer{};
    std::unique_ptr<core::network::JitterBufferStage> m_audioBuffer{};

    std::unique_ptr<core::video::DynamicVideoDecoderStage> m_videoDecoder{};
    std::unique_ptr<core::audio::DynamicAudioDecoderStage> m_audioDecoder{};
    std::unique_ptr<core::audio::AudioOutputPlayer> m_audioPlayer{};

    std::unique_ptr<QTimer> m_playoutTimer{};
    std::unique_ptr<QTimer> m_rtcpTimer{};
    std::unique_ptr<QTimer> m_telemetryTimer{};

    core::utils::ProcessCpuMonitor m_cpuMonitor{};
    core::utils::CsvMetricsLogger m_csvLogger{};

    std::deque<uint64_t> m_renderedFrameTimesUs{};
    double m_latestE2eLatencyMs{0.0};
    uint32_t m_lastVideoWidth{0};
    uint32_t m_lastVideoHeight{0};
    uint8_t m_lastVideoPt{0};
    uint8_t m_lastAudioPt{0};
    uint64_t m_telemetryTick{0};
    bool m_loggedSrAnchor{false};
};

} // namespace app::client
