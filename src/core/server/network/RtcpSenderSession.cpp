#include "RtcpSenderSession.h"

#include <chrono>

namespace core::network {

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

/// Stops transmission.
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

/// Updates current RTP stream stats to be included in next SR.
void RtcpSenderSession::updateStreamStats(uint32_t rtpTimestamp, uint32_t packetCount, uint32_t octetCount) noexcept {
    m_currentRtpTimestamp = rtpTimestamp;
    m_packetCount = packetCount;
    m_octetCount = octetCount;
}

/// Sends an RTCP Sender Report immediately.
void RtcpSenderSession::sendSenderReport() {
    if (!m_socket) {
        return;
    }

    const auto [ntpMsw, ntpLsw] = currentNtpTimestamp();

    RtcpSenderReport sr{
        .senderSsrc = m_config.ssrc,
        .ntpTimestampMsw = ntpMsw,
        .ntpTimestampLsw = ntpLsw,
        .rtpTimestamp = m_currentRtpTimestamp,
        .senderPacketCount = m_packetCount,
        .senderOctetCount = m_octetCount,
        .reportBlocks = {}
    };

    const auto bytes = RtcpPacket::serializeSenderReport(sr);
    m_socket->writeDatagram(reinterpret_cast<const char*>(bytes.data()),
                            static_cast<qint64>(bytes.size()),
                            QHostAddress(m_config.destinationHost),
                            m_config.destinationPort);
}

/// Reads incoming RTCP feedback (Receiver Reports) from clients.
void RtcpSenderSession::onReadyRead() {
    while (m_socket && m_socket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(static_cast<qsizetype>(m_socket->pendingDatagramSize()));
        m_socket->readDatagram(datagram.data(), datagram.size());

        auto rrOpt = RtcpPacket::deserializeReceiverReport(reinterpret_cast<const uint8_t*>(datagram.constData()),
                                                           static_cast<std::size_t>(datagram.size()));

        if (rrOpt.has_value()) {
            emit receiverReportReceived(*rrOpt);
        }
    }
}

/// Returns 64-bit NTP timestamp (high 32 MSW, low 32 LSW).
auto RtcpSenderSession::currentNtpTimestamp() -> std::pair<uint32_t, uint32_t> {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const auto sinceEpoch = now.time_since_epoch();

    constexpr uint64_t kNtpEpochOffsetSec = 2208988800ULL;
    const auto sec = duration_cast<seconds>(sinceEpoch).count() + kNtpEpochOffsetSec;
    const auto micros = duration_cast<microseconds>(sinceEpoch).count() % 1000000;
    const uint32_t frac = static_cast<uint32_t>((static_cast<uint64_t>(micros) << 32) / 1000000);

    return {static_cast<uint32_t>(sec), frac};
}

} // namespace core::network
