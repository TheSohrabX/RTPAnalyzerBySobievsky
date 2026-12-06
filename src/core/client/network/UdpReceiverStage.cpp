#include "UdpReceiverStage.h"

#include <chrono>
#include <vector>

#include <QHostAddress>
#include <QVariant>

namespace core::network {

/// Constructs UDP receiver stage with port configuration.
UdpReceiverStage::UdpReceiverStage(UdpReceiverConfig config, QObject* parent)
    : QObject{parent}, m_config{config} {
}

/// Destructor stops listening and releases socket.
UdpReceiverStage::~UdpReceiverStage() {
    stop();
}

/// Binds UDP socket and starts emitting received RTP packets.
auto UdpReceiverStage::start() -> bool {
    stop();
    m_socket = std::make_unique<QUdpSocket>(this);

    const auto bindFlags = QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint;

    if (!m_socket->bind(QHostAddress::AnyIPv4, m_config.listenPort, bindFlags)) {
        m_socket.reset();
        return false;
    }

    m_socket->setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption, m_config.socketBufferBytes);
    connect(m_socket.get(), &QUdpSocket::readyRead, this, &UdpReceiverStage::onReadyRead);
    return true;
}

/// Stops listening and closes UDP socket.
void UdpReceiverStage::stop() {
    if (m_socket) {
        m_socket->close();
        m_socket.reset();
    }
}

/// Returns true if socket is actively bound and listening.
auto UdpReceiverStage::isListening() const noexcept -> bool {
    return m_socket != nullptr && m_socket->state() == QAbstractSocket::BoundState;
}

/// Returns bound local UDP port.
auto UdpReceiverStage::localPort() const noexcept -> quint16 {
    return m_socket ? m_socket->localPort() : 0;
}

/// Drains all pending UDP datagrams from socket buffer.
void UdpReceiverStage::onReadyRead() {
    while (m_socket && m_socket->hasPendingDatagrams()) {
        const auto size = static_cast<qsizetype>(m_socket->pendingDatagramSize());

        if (size <= 0) {
            break;
        }

        std::vector<uint8_t> raw(static_cast<size_t>(size));
        const qint64 readLen = m_socket->readDatagram(reinterpret_cast<char*>(raw.data()), size);

        if (readLen > 0) {
            raw.resize(static_cast<size_t>(readLen));
            auto packet = RtpPacket::fromRawBytes(raw);

            if (packet.isValid()) {
                emit rtpPacketReceived(packet, static_cast<size_t>(readLen), currentSteadyUs());
            }
        }
    }
}

/// Returns monotonic steady-clock arrival timestamp in microseconds.
auto UdpReceiverStage::currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace core::network
