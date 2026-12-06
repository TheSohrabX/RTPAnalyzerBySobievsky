#include "RtcpSenderSession.h"

namespace core::network {

namespace {

constexpr uint64_t kNtpEpochOffsetSec = 2'208'988'800ULL;

/// Extracts compact middle 32-bit NTP timestamp (16.16 fixed-point seconds).
auto compactNtp32(uint32_t ntpMsw, uint32_t ntpLsw) noexcept -> uint32_t {
    return ((ntpMsw & 0xFFFFU) << 16) | ((ntpLsw >> 16) & 0xFFFFU);
}

} // namespace

/// Constructs RTCP sender session with configuration.
RtcpSenderSession::RtcpSenderSession(RtcpSenderConfig config, QObject* parent)
    : QObject{parent}, m_config{std::move(config)} {
}

/// Destructor stops timer and releases socket.
RtcpSenderSession::~RtcpSenderSession() {
    stop();
}

/// Starts periodic RTCP Sender Report transmission.
auto RtcpSenderSession::start() -> bool {
    stop();
    m_socket = std::make_unique<QUdpSocket>(this);

    if (!m_socket->bind(QHostAddress::AnyIPv4, 0)) {
        return false;
    }

    connect(m_socket.get(), &QUdpSocket::readyRead, this, &RtcpSenderSession::onReadyRead);
    m_timer = std::make_unique<QTimer>(this);
    connect(m_timer.get(), &QTimer::timeout, this, &RtcpSenderSession::sendSenderReport);
    m_timer->start(m_config.intervalMs);
    return true;
}

/// Stops transmission and releases network socket.
void RtcpSenderSession::stop() {
    if (m_timer) {
        m_timer->stop();
        m_timer.reset();
    }

    if (m_socket) {
        m_socket->close();
        m_socket.reset();
    }
}

/// Updates latest RTP stream anchor and counters for subsequent Sender Reports.
void RtcpSenderSession::updateStreamStats(uint32_t rtpTimestamp, uint32_t packetCount, uint32_t octetCount) noexcept {
    m_currentRtpTimestamp = rtpTimestamp;
    m_anchorWallTimeUs = currentWallTimeUs();
    m_hasAnchor = true;
    m_packetCount = packetCount;
    m_octetCount = octetCount;
}

/// Updates RTP clock rate used to extrapolate SR timestamps and jitter conversion.
void RtcpSenderSession::setClockRate(uint32_t clockRateHz) noexcept {
    if (clockRateHz > 0) {
        m_config.clockRateHz = clockRateHz;
    }
}

/// Returns bound local UDP port for RTCP feedback reception.
auto RtcpSenderSession::localPort() const noexcept -> quint16 {
    return m_socket ? m_socket->localPort() : 0;
}

/// Sends an RTCP Sender Report immediately.
void RtcpSenderSession::sendSenderReport() {
    if (!m_socket) {
        return;
    }

    const uint64_t nowWallUs = currentWallTimeUs();
    const auto [ntpMsw, ntpLsw] = wallTimeUsToNtp(nowWallUs);

    const RtcpSenderReport sr{
        .senderSsrc = m_config.ssrc,
        .ntpTimestampMsw = ntpMsw,
        .ntpTimestampLsw = ntpLsw,
        .rtpTimestamp = extrapolatedRtpTimestamp(nowWallUs),
        .senderPacketCount = m_packetCount,
        .senderOctetCount = m_octetCount,
        .reportBlocks = {}
    };

    const auto bytes = RtcpPacket::serializeSenderReport(sr);

    m_socket->writeDatagram(
        reinterpret_cast<const char*>(bytes.data()), static_cast<qint64>(bytes.size()),
        QHostAddress(m_config.destinationHost), m_config.destinationPort);
}

/// Reads incoming RTCP Receiver Reports from clients.
void RtcpSenderSession::onReadyRead() {
    while (m_socket && m_socket->hasPendingDatagrams()) {
        QByteArray datagram(static_cast<qsizetype>(m_socket->pendingDatagramSize()), Qt::Uninitialized);
        m_socket->readDatagram(datagram.data(), datagram.size());

        const auto rrOpt = RtcpPacket::deserializeReceiverReport(
            reinterpret_cast<const uint8_t*>(datagram.constData()), static_cast<std::size_t>(datagram.size()));

        if (rrOpt.has_value()) {
            emit receiverReportReceived(*rrOpt);

            if (!rrOpt->reportBlocks.empty()) {
                emit feedbackReceived(buildFeedbackMetrics(rrOpt->reportBlocks.front(), currentWallTimeUs()));
            }
        }
    }
}

/// Returns current system clock timestamp in microseconds since Unix epoch.
auto RtcpSenderSession::currentWallTimeUs() noexcept -> uint64_t {
    const auto sinceEpoch = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(sinceEpoch).count());
}

/// Converts Unix epoch microseconds to 64-bit NTP timestamp (MSW, LSW).
auto RtcpSenderSession::wallTimeUsToNtp(uint64_t wallTimeUs) noexcept -> std::pair<uint32_t, uint32_t> {
    const uint64_t sec = (wallTimeUs / 1'000'000ULL) + kNtpEpochOffsetSec;
    const uint64_t micros = wallTimeUs % 1'000'000ULL;
    const uint32_t frac = static_cast<uint32_t>((micros << 32) / 1'000'000ULL);
    return {static_cast<uint32_t>(sec), frac};
}

/// Extrapolates exact RTP timestamp aligned to the provided wall clock instant.
auto RtcpSenderSession::extrapolatedRtpTimestamp(uint64_t wallTimeUs) const noexcept -> uint32_t {
    if (!m_hasAnchor || wallTimeUs <= m_anchorWallTimeUs) {
        return m_currentRtpTimestamp;
    }

    const uint64_t deltaUs = wallTimeUs - m_anchorWallTimeUs;
    const uint64_t deltaTicks = (deltaUs * m_config.clockRateHz) / 1'000'000ULL;
    return m_currentRtpTimestamp + static_cast<uint32_t>(deltaTicks);
}

/// Computes RFC 3550 RTT and loss summary from a received report block.
auto RtcpSenderSession::buildFeedbackMetrics(const RtcpReportBlock& rb, uint64_t nowWallUs) const noexcept
    -> RtcpFeedbackMetrics {
    const auto [ntpMsw, ntpLsw] = wallTimeUsToNtp(nowWallUs);
    const uint32_t nowCompact = compactNtp32(ntpMsw, ntpLsw);
    double rttMs = 0.0;

    if (rb.lastSrTimestamp != 0U) {
        const uint32_t elapsed = nowCompact - rb.lastSrTimestamp;

        if (elapsed >= rb.delaySinceLastSr) {
            rttMs = (static_cast<double>(elapsed - rb.delaySinceLastSr) * 1000.0) / 65536.0;
        }
    }

    const double clockMsDiv = (m_config.clockRateHz > 0) ? (static_cast<double>(m_config.clockRateHz) / 1000.0) : 90.0;

    return RtcpFeedbackMetrics{
        .fractionLostPercent = (static_cast<double>(rb.fractionLost) * 100.0) / 256.0,
        .cumulativeLost = rb.cumulativeLost,
        .interarrivalJitterMs = static_cast<double>(rb.interarrivalJitter) / clockMsDiv,
        .roundTripTimeMs = rttMs
    };
}

} // namespace core::network
