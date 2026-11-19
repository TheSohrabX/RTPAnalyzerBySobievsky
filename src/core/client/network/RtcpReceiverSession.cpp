#include "RtcpReceiverSession.h"

namespace core::network {

/// Constructs client RTCP receiver session.
RtcpReceiverSession::RtcpReceiverSession(RtcpReceiverConfig config, QObject* parent)
    : QObject{parent}, m_config{config} {
}

/// Destructor stops listening.
RtcpReceiverSession::~RtcpReceiverSession() {
    stop();
}

/// Starts listening for RTCP packets on configured UDP port.
auto RtcpReceiverSession::start() -> bool {
    stop();

    m_socket = std::make_unique<QUdpSocket>(this);

    if (!m_socket->bind(QHostAddress::AnyIPv4, m_config.listenPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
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
}

/// Sends an RTCP Receiver Report (RR) with latest reception statistics back to server.
void RtcpReceiverSession::sendReceiverReport(const QHostAddress& serverAddress,
                                             quint16 serverPort,
                                             const RtcpReportBlock& reportBlock) {
    if (!m_socket) {
        return;
    }

    RtcpReceiverReport rr{
        .receiverSsrc = m_config.receiverSsrc,
        .reportBlocks = {reportBlock}
    };

    const auto bytes = RtcpPacket::serializeReceiverReport(rr);
    m_socket->writeDatagram(reinterpret_cast<const char*>(bytes.data()),
                            static_cast<qint64>(bytes.size()),
                            serverAddress,
                            serverPort);
}

/// Reads incoming RTCP Sender Reports.
void RtcpReceiverSession::onReadyRead() {
    while (m_socket && m_socket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(static_cast<qsizetype>(m_socket->pendingDatagramSize()));
        m_socket->readDatagram(datagram.data(), datagram.size());

        auto srOpt = RtcpPacket::deserializeSenderReport(reinterpret_cast<const uint8_t*>(datagram.constData()),
                                                         static_cast<std::size_t>(datagram.size()));

        if (srOpt.has_value()) {
            emit senderReportReceived(*srOpt);
        }
    }
}

} // namespace core::network
