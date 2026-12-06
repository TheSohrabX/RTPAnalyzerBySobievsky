#include "UdpSenderStage.h"

namespace core::network {

/// Constructs UDP sender stage.
UdpSenderStage::UdpSenderStage(UdpTransportConfig config)
    : m_config{std::move(config)},
      m_socket{std::make_unique<QUdpSocket>()},
      m_targetAddress{QString::fromStdString(m_config.destinationIp)} {
}

/// Destructor.
UdpSenderStage::~UdpSenderStage() {
    if (m_socket) {
        m_socket->close();
    }
}

/// Move constructor.
UdpSenderStage::UdpSenderStage(UdpSenderStage&&) noexcept = default;

/// Move assignment operator.
auto UdpSenderStage::operator=(UdpSenderStage&&) noexcept -> UdpSenderStage& = default;

/// Transmits RTP packets over UDP and returns detailed batch summary.
auto UdpSenderStage::process(std::vector<RtpPacket> packets) -> std::optional<UdpSendSummary> {
    if (packets.empty() || !m_socket) {
        return std::nullopt;
    }

    UdpSendSummary summary{};

    for (const auto& packet : packets) {
        auto wireBytes = packet.serialize();

        const auto sent = m_socket->writeDatagram(
            reinterpret_cast<const char*>(wireBytes.data()), static_cast<qint64>(wireBytes.size()),
            m_targetAddress, m_config.destinationPort);

        if (sent > 0) {
            ++summary.packetCount;
            summary.totalWireBytes += static_cast<size_t>(sent);
            summary.totalPayloadOctets += packet.payload().size();
            summary.lastRtpTimestamp = packet.timestamp();
            summary.lastPayloadType = packet.payloadType();
        }
    }

    return summary;
}

/// Dynamically updates destination IP and port.
void UdpSenderStage::updateDestination(const std::string& ip, uint16_t port) {
    m_config.destinationIp = ip;
    m_config.destinationPort = port;
    m_targetAddress = QHostAddress(QString::fromStdString(ip));
}

} // namespace core::network
