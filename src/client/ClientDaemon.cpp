#include "ClientDaemon.h"

#include <chrono>
#include <cstring>
#include <iomanip>
#include <sstream>

#include <QHostAddress>
#include <QTime>
#include <QVideoFrameFormat>

namespace app::client {

namespace {

constexpr uint32_t kClientVideoRtcpSsrc = 0x20304050;
constexpr uint32_t kClientAudioRtcpSsrc = 0x60708090;
constexpr int kPlayoutIntervalMs = 5;
constexpr int kRtcpReportIntervalMs = 1000;
constexpr int kTelemetryIntervalMs = 1000;
constexpr const char* kClientCsvHeader =
    "tick_s,buffer_target_ms,video_codec,video_pt,video_res,audio_codec,audio_pt,"
    "e2e_latency_ms,video_loss_pct,audio_loss_pct,video_jitter_ms,audio_jitter_ms,"
    "throughput_kbps,video_kbps,audio_kbps,video_pps,audio_pps,buf_occ_ms,buf_occ_pct,"
    "buf_pkts,buf_underflows,buf_late_drops,buf_reordered,rendered_fps,client_cpu_pct";

/// Converts VideoCodecType enum to concise display name.
auto videoCodecLabel(core::video::VideoCodecType codec) -> QString {
    return (codec == core::video::VideoCodecType::VP8) ? QStringLiteral("VP8") : QStringLiteral("H264");
}

/// Converts AudioCodecType enum to concise display name.
auto audioCodecLabel(core::audio::AudioCodecType codec) -> QString {
    return (codec == core::audio::AudioCodecType::Pcmu) ? QStringLiteral("PCMU") : QStringLiteral("Opus");
}

/// Validates optional server IP string (empty, "*", "0.0.0.0", "localhost", or IP literal).
auto isValidServerHost(const QString& rawHost) -> bool {
    const QString trimmed = rawHost.trimmed();

    if (trimmed.isEmpty() || trimmed == QStringLiteral("*") || trimmed == QStringLiteral("0.0.0.0") ||
        trimmed.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0) {
        return true;
    }

    QHostAddress parsed{};
    return parsed.setAddress(trimmed);
}

/// Returns human-readable display label for configured server host filter.
auto serverHostLabel(const QString& rawHost) -> QString {
    const QString trimmed = rawHost.trimmed();

    if (trimmed.isEmpty() || trimmed == QStringLiteral("*") || trimmed == QStringLiteral("0.0.0.0")) {
        return QStringLiteral("Any");
    }

    return trimmed;
}

} // namespace

/// Constructs client daemon.
ClientDaemon::ClientDaemon(QObject* parent) : QObject{parent} {
}

/// Destructor stops all listening sockets and playback pipelines.
ClientDaemon::~ClientDaemon() {
    stop();
}

/// Returns true when actively listening for RTP/RTCP streams.
auto ClientDaemon::isListening() const noexcept -> bool {
    return m_isListening.load();
}

/// Returns true when 1-Hz CSV metrics logging is active.
auto ClientDaemon::isCsvRecording() const noexcept -> bool {
    return m_csvLogger.isActive();
}

/// Starts UDP RTP/RTCP reception, jitter buffers, decoders, and audio output.
auto ClientDaemon::start(const ClientConfig& config) -> bool {
    if (m_isListening.load()) {
        stop();
    }

    m_config = config;
    m_videoStats.reset();
    m_audioStats.reset();
    m_renderedFrameTimesUs.clear();
    m_latestE2eLatencyMs = 0.0;
    m_lastVideoWidth = 0;
    m_lastVideoHeight = 0;
    m_lastVideoPt = 0;
    m_lastAudioPt = 0;
    m_telemetryTick = 0;
    m_loggedSrAnchor = false;
    m_cpuMonitor.reset();

    if (!isValidServerHost(m_config.serverHost)) {
        emit errorOccurred(
            QStringLiteral("Invalid Server IP '%1'. Enter an IPv4 address (e.g. 192.168.1.10) or 0.0.0.0 for any.")
                .arg(m_config.serverHost));

        return false;
    }

    if (!initializeMediaSessions()) {
        emit errorOccurred(
            QStringLiteral("Could not bind UDP ports %1/%2/%3/%4. Check if another client is using them.")
                .arg(m_config.videoPort)
                .arg(m_config.videoRtcpPort)
                .arg(m_config.audioPort)
                .arg(m_config.audioRtcpPort));

        stop();
        return false;
    }

    startTimers();
    m_isListening.store(true);

    emitEvent(QStringLiteral("Listening (Server=%1) on Video:%2/%3 Audio:%4/%5 (Buffer=%6 ms)")
                  .arg(serverHostLabel(m_config.serverHost))
                  .arg(m_config.videoPort)
                  .arg(m_config.videoRtcpPort)
                  .arg(m_config.audioPort)
                  .arg(m_config.audioRtcpPort)
                  .arg(m_config.jitterBufferMs));

    emit listeningStateChanged(true);
    return true;
}

/// Initializes video and audio UDP sockets, RTCP sessions, buffers, and decoders.
auto ClientDaemon::initializeMediaSessions() -> bool {
    m_videoBuffer = std::make_unique<core::network::JitterBufferStage>(
        core::network::JitterBufferConfig{m_config.jitterBufferMs, 90000, 33, 1024, m_config.flushOnCodecSwitch});

    m_audioBuffer = std::make_unique<core::network::JitterBufferStage>(
        core::network::JitterBufferConfig{m_config.jitterBufferMs, 48000, 20, 256, m_config.flushOnCodecSwitch});

    m_videoDecoder = std::make_unique<core::video::DynamicVideoDecoderStage>();
    m_videoDecoder->setCodecSwitchCallback([this](const core::video::VideoCodecSwitchEvent& ev) {
        emitEvent(QStringLiteral("Video codec switched %1 -> %2 (PT=%3), pause=%4 ms")
                      .arg(videoCodecLabel(ev.previousCodec), videoCodecLabel(ev.newCodec))
                      .arg(ev.payloadType)
                      .arg(ev.recoveryPauseMs, 0, 'f', 1));
    });

    m_audioDecoder = std::make_unique<core::audio::DynamicAudioDecoderStage>();
    m_audioDecoder->setCodecSwitchCallback([this](const core::audio::AudioCodecSwitchEvent& ev) {
        emitEvent(QStringLiteral("Audio codec switched %1 -> %2 (PT=%3), pause=%4 ms")
                      .arg(audioCodecLabel(ev.previousCodec), audioCodecLabel(ev.newCodec))
                      .arg(ev.payloadType)
                      .arg(ev.recoveryPauseMs, 0, 'f', 1));
    });

    m_videoReceiver = std::make_unique<core::network::UdpReceiverStage>(
        core::network::UdpReceiverConfig{m_config.videoPort, 4 * 1024 * 1024, m_config.serverHost}, this);

    m_audioReceiver = std::make_unique<core::network::UdpReceiverStage>(
        core::network::UdpReceiverConfig{m_config.audioPort, 4 * 1024 * 1024, m_config.serverHost}, this);

    m_videoRtcp = std::make_unique<core::network::RtcpReceiverSession>(
        core::network::RtcpReceiverConfig{kClientVideoRtcpSsrc, m_config.videoRtcpPort, m_config.serverHost}, this);

    m_audioRtcp = std::make_unique<core::network::RtcpReceiverSession>(
        core::network::RtcpReceiverConfig{kClientAudioRtcpSsrc, m_config.audioRtcpPort, m_config.serverHost}, this);

    connect(m_videoReceiver.get(), &core::network::UdpReceiverStage::rtpPacketReceived, this,
            &ClientDaemon::onVideoRtpReceived);

    connect(m_audioReceiver.get(), &core::network::UdpReceiverStage::rtpPacketReceived, this,
            &ClientDaemon::onAudioRtpReceived);

    connect(m_videoRtcp.get(), &core::network::RtcpReceiverSession::senderReportReceived, this,
            [this](const core::network::RtcpSenderReport& sr) {
                if (!m_loggedSrAnchor) {
                    m_loggedSrAnchor = true;
                    emitEvent(QStringLiteral("RTCP SR locked (SSRC=0x%1, pkts=%2)")
                                  .arg(sr.senderSsrc, 8, 16, QLatin1Char('0'))
                                  .arg(sr.senderPacketCount));
                }
            });

    if (!m_videoReceiver->start() || !m_audioReceiver->start() || !m_videoRtcp->start() || !m_audioRtcp->start()) {
        return false;
    }

    if (m_config.enableAudioPlayback) {
        m_audioPlayer = std::make_unique<core::audio::AudioOutputPlayer>(this);
        m_audioPlayer->start();
    }

    return true;
}

/// Initializes playout, RTCP RR, and telemetry periodic timers.
void ClientDaemon::startTimers() {
    m_playoutTimer = std::make_unique<QTimer>(this);
    m_playoutTimer->setTimerType(Qt::PreciseTimer);
    connect(m_playoutTimer.get(), &QTimer::timeout, this, &ClientDaemon::onPlayoutTick);
    m_playoutTimer->start(kPlayoutIntervalMs);

    m_rtcpTimer = std::make_unique<QTimer>(this);
    connect(m_rtcpTimer.get(), &QTimer::timeout, this, &ClientDaemon::onRtcpReportTick);
    m_rtcpTimer->start(kRtcpReportIntervalMs);

    m_telemetryTimer = std::make_unique<QTimer>(this);
    connect(m_telemetryTimer.get(), &QTimer::timeout, this, &ClientDaemon::onTelemetryTick);
    m_telemetryTimer->start(kTelemetryIntervalMs);
}

/// Stops reception and releases sockets and decoders.
void ClientDaemon::stop() {
    if (!m_isListening.load() && !m_videoReceiver && !m_audioReceiver) {
        return;
    }

    m_isListening.store(false);
    m_playoutTimer.reset();
    m_rtcpTimer.reset();
    m_telemetryTimer.reset();

    if (m_audioPlayer) {
        m_audioPlayer->stop();
        m_audioPlayer.reset();
    }

    m_videoReceiver.reset();
    m_audioReceiver.reset();
    m_videoRtcp.reset();
    m_audioRtcp.reset();
    m_videoDecoder.reset();
    m_audioDecoder.reset();
    m_videoBuffer.reset();
    m_audioBuffer.reset();
    emit listeningStateChanged(false);
}

/// Resizes client jitter buffer depth dynamically at runtime (20..500 ms).
void ClientDaemon::setJitterBufferMs(uint32_t latencyMs) {
    m_config.jitterBufferMs = latencyMs;

    if (m_videoBuffer) {
        m_videoBuffer->setTargetLatencyMs(latencyMs);
    }

    if (m_audioBuffer) {
        m_audioBuffer->setTargetLatencyMs(latencyMs);
    }

    emitEvent(QStringLiteral("Jitter buffer resized live to %1 ms").arg(latencyMs));
}

/// Toggles stale-packet buffer flush upon payload-type codec change.
void ClientDaemon::setFlushOnCodecSwitch(bool enabled) {
    m_config.flushOnCodecSwitch = enabled;

    if (m_videoBuffer) {
        m_videoBuffer->setFlushOnPayloadTypeChange(enabled);
    }

    if (m_audioBuffer) {
        m_audioBuffer->setFlushOnPayloadTypeChange(enabled);
    }
}

/// Updates audio playback volume [0.0, 1.0].
void ClientDaemon::setAudioVolume(float volume) {
    if (m_audioPlayer) {
        m_audioPlayer->setVolume(volume);
    }
}

/// Toggles audio output mute state.
void ClientDaemon::setAudioMuted(bool muted) {
    if (m_audioPlayer) {
        m_audioPlayer->setMuted(muted);
    }
}

/// Starts recording 1-Hz client metrics to a CSV file.
auto ClientDaemon::startCsvRecording(const QString& filePath) -> bool {
    const bool ok = m_csvLogger.start(filePath.toStdString(), kClientCsvHeader);
    emit csvRecordingStateChanged(ok);
    return ok;
}

/// Stops active CSV recording.
void ClientDaemon::stopCsvRecording() {
    m_csvLogger.stop();
    emit csvRecordingStateChanged(false);
}

/// Processes an incoming video RTP packet into stats tracker and jitter buffer.
void ClientDaemon::onVideoRtpReceived(const core::network::RtpPacket& packet, size_t wireBytes, uint64_t arrivalUs) {
    m_videoStats.recordPacket(packet, wireBytes, arrivalUs);
    m_lastVideoPt = packet.payloadType();

    if (m_videoBuffer) {
        m_videoBuffer->push(packet, arrivalUs);
    }
}

/// Processes an incoming audio RTP packet into stats tracker and jitter buffer.
void ClientDaemon::onAudioRtpReceived(const core::network::RtpPacket& packet, size_t wireBytes, uint64_t arrivalUs) {
    m_audioStats.recordPacket(packet, wireBytes, arrivalUs);
    m_lastAudioPt = packet.payloadType();

    if (m_audioBuffer) {
        m_audioBuffer->push(packet, arrivalUs);
    }
}

/// Drains ready audio and video packets from jitter buffers at 5 ms cadence.
void ClientDaemon::onPlayoutTick() {
    const uint64_t nowUs = currentSteadyUs();

    if (m_audioBuffer) {
        for (auto& pkt : m_audioBuffer->popReady(nowUs)) {
            decodeAudioPacket(std::move(pkt));
        }
    }

    if (m_videoBuffer) {
        for (auto& pkt : m_videoBuffer->popReady(nowUs)) {
            decodeVideoPacket(std::move(pkt), nowUs);
        }
    }
}

/// Decodes one ready video RTP packet and emits QVideoFrame if complete.
void ClientDaemon::decodeVideoPacket(core::network::RtpPacket packet, uint64_t nowUs) {
    if (!m_videoDecoder) {
        return;
    }

    auto decoded = m_videoDecoder->process(std::move(packet));

    if (!decoded.has_value() || !decoded->frame.isValid()) {
        return;
    }

    const auto& fmt = decoded->frame.format();

    if (fmt.width != m_lastVideoWidth || fmt.height != m_lastVideoHeight) {
        m_lastVideoWidth = fmt.width;
        m_lastVideoHeight = fmt.height;
        emitEvent(QStringLiteral("Video resolution active: %1x%2").arg(fmt.width).arg(fmt.height));
    }

    if (m_videoRtcp) {
        const auto latencyOpt = m_videoRtcp->estimateEndToEndLatencyMs(decoded->rtpTimestamp, 90000);

        if (latencyOpt.has_value()) {
            m_latestE2eLatencyMs = *latencyOpt;
        }
    }

    m_renderedFrameTimesUs.push_back(nowUs);
    emit videoFrameReady(buildQVideoFrame(decoded->frame));
}

/// Decodes one ready audio RTP packet and writes PCM to AudioOutputPlayer.
void ClientDaemon::decodeAudioPacket(core::network::RtpPacket packet) {
    if (!m_audioDecoder) {
        return;
    }

    auto decoded = m_audioDecoder->process(std::move(packet));

    if (decoded.has_value() && decoded->frame.isValid() && m_audioPlayer) {
        m_audioPlayer->writePcm(decoded->frame.payload());
    }
}

/// Converts RGBA RawVideoFrame into a Qt6 QVideoFrame.
auto ClientDaemon::buildQVideoFrame(const core::video::RawVideoFrame& raw) -> QVideoFrame {
    const int w = static_cast<int>(raw.format().width);
    const int h = static_cast<int>(raw.format().height);
    const QVideoFrameFormat qtFmt(QSize(w, h), QVideoFrameFormat::Format_RGBA8888);
    QVideoFrame frame(qtFmt);

    if (frame.map(QVideoFrame::WriteOnly)) {
        const int dstStride = frame.bytesPerLine(0);
        const int srcStride = w * 4;
        uchar* dst = frame.bits(0);
        const uint8_t* src = raw.payload().data();

        for (int y = 0; y < h; ++y) {
            std::memcpy(dst + (y * dstStride), src + (y * srcStride), static_cast<size_t>(srcStride));
        }

        frame.unmap();
    }

    return frame;
}

/// Sends periodic RTCP Receiver Reports (RR) for both video and audio streams.
void ClientDaemon::onRtcpReportTick() {
    if (m_videoRtcp && m_videoRtcp->hasSenderAnchor()) {
        const auto rb = m_videoStats.buildRtcpReportBlock(m_videoRtcp->lastSrCompactNtp(),
                                                          m_videoRtcp->delaySinceLastSr());

        m_videoRtcp->sendAutoReceiverReport(rb);
    }

    if (m_audioRtcp && m_audioRtcp->hasSenderAnchor()) {
        const auto rb = m_audioStats.buildRtcpReportBlock(m_audioRtcp->lastSrCompactNtp(),
                                                          m_audioRtcp->delaySinceLastSr());

        m_audioRtcp->sendAutoReceiverReport(rb);
    }
}

/// Collects 1-Hz telemetry snapshot, updates CSV, and notifies UI.
void ClientDaemon::onTelemetryTick() {
    const uint64_t nowUs = currentSteadyUs();

    while (!m_renderedFrameTimesUs.empty() && nowUs >= m_renderedFrameTimesUs.front() &&
           (nowUs - m_renderedFrameTimesUs.front()) > 1'000'000ULL) {
        m_renderedFrameTimesUs.pop_front();
    }

    const auto vStats = m_videoStats.snapshot(nowUs);
    const auto aStats = m_audioStats.snapshot(nowUs);
    const auto bufStats = m_videoBuffer ? m_videoBuffer->stats(nowUs) : core::network::JitterBufferStats{};

    const ClientTelemetry t{
        .endToEndLatencyMs = m_latestE2eLatencyMs,
        .videoPacketLossPercent = vStats.packetLossPercent,
        .audioPacketLossPercent = aStats.packetLossPercent,
        .videoJitterMs = vStats.interarrivalJitterMs,
        .audioJitterMs = aStats.interarrivalJitterMs,
        .videoThroughputKbps = vStats.throughputKbps,
        .audioThroughputKbps = aStats.throughputKbps,
        .totalThroughputKbps = vStats.throughputKbps + aStats.throughputKbps,
        .videoPacketRatePps = vStats.packetRatePps,
        .audioPacketRatePps = aStats.packetRatePps,
        .totalPacketRatePps = vStats.packetRatePps + aStats.packetRatePps,
        .bufferOccupancyMs = bufStats.occupancyMs,
        .bufferOccupancyPercent = bufStats.occupancyPercent,
        .bufferQueuedPackets = bufStats.queuedPackets,
        .bufferUnderflowCount = bufStats.underflowCount,
        .bufferLateDropCount = bufStats.droppedLatePackets,
        .bufferReorderedCount = bufStats.reorderedPackets,
        .bufferFlushedCount = bufStats.flushedOnSwitchPackets,
        .targetBufferMs = bufStats.targetLatencyMs,
        .renderedVideoFps = static_cast<double>(m_renderedFrameTimesUs.size()),
        .videoWidth = m_lastVideoWidth,
        .videoHeight = m_lastVideoHeight,
        .activeVideoCodec = (vStats.packetsReceived > 0 && m_videoDecoder)
                                ? videoCodecLabel(m_videoDecoder->codec())
                                : QStringLiteral("Waiting"),
        .activeVideoPt = m_lastVideoPt,
        .activeAudioCodec = (aStats.packetsReceived > 0 && m_audioDecoder)
                                ? audioCodecLabel(m_audioDecoder->codec())
                                : QStringLiteral("Waiting"),
        .activeAudioPt = m_lastAudioPt,
        .clientCpuPercent = m_cpuMonitor.sampleCpuPercent(),
        .audioPeakLevel = m_audioPlayer ? m_audioPlayer->peakLevel() : 0.0F,
        .totalVideoPackets = vStats.packetsReceived,
        .totalAudioPackets = aStats.packetsReceived,
        .rtcpSrReceived = (m_videoRtcp ? m_videoRtcp->senderReportsReceived() : 0) +
                          (m_audioRtcp ? m_audioRtcp->senderReportsReceived() : 0),
        .rtcpRrSent = (m_videoRtcp ? m_videoRtcp->receiverReportsSent() : 0) +
                      (m_audioRtcp ? m_audioRtcp->receiverReportsSent() : 0),
        .videoSsrc = vStats.ssrc,
        .audioSsrc = aStats.ssrc
    };

    ++m_telemetryTick;
    logTelemetryRow(t);
    emit telemetryUpdated(t);
}

/// Appends one telemetry row to active CSV logger.
void ClientDaemon::logTelemetryRow(const ClientTelemetry& t) {
    if (!m_csvLogger.isActive()) {
        return;
    }

    std::ostringstream oss;

    oss << std::fixed << std::setprecision(2) << m_telemetryTick << ',' << t.targetBufferMs << ','
        << t.activeVideoCodec.toStdString() << ',' << static_cast<int>(t.activeVideoPt) << ',' << t.videoWidth << 'x'
        << t.videoHeight << ',' << t.activeAudioCodec.toStdString() << ',' << static_cast<int>(t.activeAudioPt) << ','
        << t.endToEndLatencyMs << ',' << t.videoPacketLossPercent << ',' << t.audioPacketLossPercent << ','
        << t.videoJitterMs << ',' << t.audioJitterMs << ',' << t.totalThroughputKbps << ',' << t.videoThroughputKbps
        << ',' << t.audioThroughputKbps << ',' << t.videoPacketRatePps << ',' << t.audioPacketRatePps << ','
        << t.bufferOccupancyMs << ',' << t.bufferOccupancyPercent << ',' << t.bufferQueuedPackets << ','
        << t.bufferUnderflowCount << ',' << t.bufferLateDropCount << ',' << t.bufferReorderedCount << ','
        << t.renderedVideoFps << ',' << t.clientCpuPercent;

    m_csvLogger.writeRow(oss.str());
}

/// Formats and emits a timestamped diagnostic event message.
void ClientDaemon::emitEvent(const QString& message) {
    const QString stamped = QStringLiteral("[%1] %2").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                                          message);

    emit eventLogged(stamped);
}

/// Returns monotonic steady-clock timestamp in microseconds.
auto ClientDaemon::currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace app::client
