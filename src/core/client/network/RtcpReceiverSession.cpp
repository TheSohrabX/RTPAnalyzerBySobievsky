#include "RtcpReceiverSession.h"

namespace core::network {

namespace {

constexpr uint64_t kNtpEpochOffsetSec = 2'208'988'800ULL;

/// Extracts compact middle 32-bit NTP timestamp (16.16 fixed-point seconds).
auto compactNtp32(uint32_t ntpMsw, uint32_t ntpLsw) noexcept -> uint32_t {
    return ((ntpMsw & 0xFFFFU) << 16) | ((ntpLsw >> 16) & 0xFFFFU);
}

/// Parses optional server IP filter string (empty, "*", or "0.0.0.0" accepts any host).
auto parseAllowedRtcpSender(const QString& rawHost) -> QHostAddress {
    const QString trimmed = rawHost.trimmed();

    if (trimmed.isEmpty() || trimmed == QStringLiteral("*") || trimmed == QStringLiteral("0.0.0.0")) {
        return {};
    }

    if (trimmed.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0) {
        return QHostAddress::LocalHost;
    }

    return QHostAddress{trimmed};
}

} // namespace

/// Constructs client RTCP receiver session.
RtcpReceiverSession::RtcpReceiverSession(RtcpReceiverConfig config, QObject* parent)
    : QObject{parent},
      m_config{std::move(config)},
      m_allowedSender{parseAllowedRtcpSender(m_config.allowedSenderHost)} {
}

/// Destructor stops listening.
RtcpReceiverSession::~RtcpReceiverSession() {
    stop();
}

/// Starts listening for RTCP packets on configured UDP port.
auto RtcpReceiverSession::start() -> bool {
    stop();
    m_socket = std::make_unique<QUdpSocket>(this);
    const auto flags = QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint;

    if (!m_socket->bind(QHostAddress::AnyIPv4, m_config.listenPort, flags)) {
        m_socket.reset();
        return false;
    }

    connect(m_socket.get(), &QUdpSocket::readyRead, this, &RtcpReceiverSession::onReadyRead);
    return true;
}

/// Stops listening and releases socket.
void RtcpReceiverSession::stop() {
    if (m_socket) {
        m_socket->close();
        m_socket.reset();
    }

    m_hasSenderEndpoint = false;
    m_hasSrAnchor = false;
}

/// Sends an RTCP Receiver Report (RR) to an explicit server endpoint.
void RtcpReceiverSession::sendReceiverReport(const QHostAddress& serverAddress,
                                             quint16 serverPort,
                                             const RtcpReportBlock& reportBlock) {
    if (!m_socket || serverPort == 0) {
        return;
    }

    const RtcpReceiverReport rr{.receiverSsrc = m_config.receiverSsrc, .reportBlocks = {reportBlock}};
    const auto bytes = RtcpPacket::serializeReceiverReport(rr);

    const qint64 sent = m_socket->writeDatagram(
        reinterpret_cast<const char*>(bytes.data()), static_cast<qint64>(bytes.size()), serverAddress, serverPort);

    if (sent > 0) {
        ++m_rrSentCount;
    }
}

/// Sends an RTCP Receiver Report back to the last learned SR sender endpoint.
auto RtcpReceiverSession::sendAutoReceiverReport(const RtcpReportBlock& reportBlock) -> bool {
    if (!m_hasSenderEndpoint || m_lastSenderPort == 0) {
        return false;
    }

    sendReceiverReport(m_lastSenderAddress, m_lastSenderPort, reportBlock);
    return true;
}

/// Returns compact 32-bit LSR field from the latest received Sender Report.
auto RtcpReceiverSession::lastSrCompactNtp() const noexcept -> uint32_t {
    return m_lastSrCompactNtp;
}

/// Computes RFC 3550 DLSR (1/65536 s units) elapsed since last received SR.
auto RtcpReceiverSession::delaySinceLastSr() const noexcept -> uint32_t {
    if (!m_hasSrAnchor) {
        return 0;
    }

    const uint64_t nowUs = currentSteadyUs();
    const uint64_t deltaUs = (nowUs >= m_lastSrArrivalSteadyUs) ? (nowUs - m_lastSrArrivalSteadyUs) : 0;
    return static_cast<uint32_t>((deltaUs * 65536ULL) / 1'000'000ULL);
}

/// Estimates end-to-end latency in ms from SR NTP-to-RTP anchor for frameRtpTs.
auto RtcpReceiverSession::estimateEndToEndLatencyMs(uint32_t frameRtpTs, uint32_t clockRateHz) const noexcept
    -> std::optional<double> {
    if (!m_hasSrAnchor || clockRateHz == 0) {
        return std::nullopt;
    }

    const int32_t tsDelta = static_cast<int32_t>(frameRtpTs - m_srRtpTimestamp);
    const int64_t mediaDeltaUs = (static_cast<int64_t>(tsDelta) * 1'000'000LL) / static_cast<int64_t>(clockRateHz);
    const int64_t captureWallUs = static_cast<int64_t>(m_srWallTimeUs) + mediaDeltaUs;
    const int64_t nowWallUs = static_cast<int64_t>(currentWallTimeUs());
    const double latencyMs = static_cast<double>(nowWallUs - captureWallUs) / 1000.0;

    if (latencyMs < -50.0 || latencyMs > 30'000.0) {
        return std::nullopt;
    }

    return (latencyMs > 0.0) ? latencyMs : 0.0;
}

/// Returns true once at least one Sender Report has been received.
auto RtcpReceiverSession::hasSenderAnchor() const noexcept -> bool {
    return m_hasSrAnchor;
}

/// Returns total number of Sender Reports received during this session.
auto RtcpReceiverSession::senderReportsReceived() const noexcept -> uint64_t {
    return m_srReceivedCount;
}

/// Returns total number of Receiver Reports transmitted during this session.
auto RtcpReceiverSession::receiverReportsSent() const noexcept -> uint64_t {
    return m_rrSentCount;
}

/// Reads incoming RTCP Sender Reports and records sender address/timing anchor.
void RtcpReceiverSession::onReadyRead() {
    while (m_socket && m_socket->hasPendingDatagrams()) {
        QByteArray datagram(static_cast<qsizetype>(m_socket->pendingDatagramSize()), Qt::Uninitialized);
        QHostAddress senderAddr{};
        quint16 senderPort{0};
        m_socket->readDatagram(datagram.data(), datagram.size(), &senderAddr, &senderPort);

        if (!matchesAllowedSender(senderAddr)) {
            continue;
        }

        const auto srOpt = RtcpPacket::deserializeSenderReport(
            reinterpret_cast<const uint8_t*>(datagram.constData()), static_cast<std::size_t>(datagram.size()));

        if (srOpt.has_value()) {
            m_lastSenderAddress = senderAddr;
            m_lastSenderPort = senderPort;
            m_hasSenderEndpoint = true;
            m_lastSrCompactNtp = compactNtp32(srOpt->ntpTimestampMsw, srOpt->ntpTimestampLsw);
            m_lastSrArrivalSteadyUs = currentSteadyUs();
            m_srWallTimeUs = ntpToWallTimeUs(srOpt->ntpTimestampMsw, srOpt->ntpTimestampLsw);
            m_srRtpTimestamp = srOpt->rtpTimestamp;
            m_hasSrAnchor = true;
            ++m_srReceivedCount;
            emit senderReportReceived(*srOpt);
        }
    }
}

/// Checks whether incoming RTCP sender matches optional server IP filter.
auto RtcpReceiverSession::matchesAllowedSender(const QHostAddress& sender) const noexcept -> bool {
    if (m_allowedSender.isNull()) {
        return true;
    }

    return sender.isEqual(m_allowedSender, QHostAddress::ConvertV4MappedToIPv4);
}

/// Converts 64-bit NTP timestamp to Unix epoch microseconds.
auto RtcpReceiverSession::ntpToWallTimeUs(uint32_t ntpMsw, uint32_t ntpLsw) noexcept -> uint64_t {
    const uint64_t unixSec = (ntpMsw >= kNtpEpochOffsetSec) ? (static_cast<uint64_t>(ntpMsw) - kNtpEpochOffsetSec) : 0;
    const uint64_t micros = (static_cast<uint64_t>(ntpLsw) * 1'000'000ULL) >> 32;
    return (unixSec * 1'000'000ULL) + micros;
}

/// Returns current system wall clock in microseconds since Unix epoch.
auto RtcpReceiverSession::currentWallTimeUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

/// Returns current monotonic steady clock in microseconds.
auto RtcpReceiverSession::currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace core::network
