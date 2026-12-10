#pragma once

#include <cstdint>
#include <memory>

#include <QHostAddress>
#include <QObject>
#include <QString>
#include <QUdpSocket>

#include "RtpPacket.h"

namespace core::network {

/// Configuration for client-side UDP RTP packet reception.
struct UdpReceiverConfig {
    quint16 listenPort{5004};
    int socketBufferBytes{4 * 1024 * 1024};
    QString allowedSenderHost{};
};

/// Client-side UDP listener receiving and parsing RFC 3550 RTP datagrams.
class UdpReceiverStage : public QObject {
    Q_OBJECT

public:
    /// Constructs UDP receiver stage with port configuration.
    explicit UdpReceiverStage(UdpReceiverConfig config, QObject* parent = nullptr);

    /// Destructor stops listening and releases socket.
    ~UdpReceiverStage() override;

    /// Binds UDP socket and starts emitting received RTP packets.
    auto start() -> bool;

    /// Stops listening and closes UDP socket.
    void stop();

    /// Returns true if socket is actively bound and listening.
    [[nodiscard]] auto isListening() const noexcept -> bool;

    /// Returns bound local UDP port.
    [[nodiscard]] auto localPort() const noexcept -> quint16;

signals:
    /// Emitted for every valid RTP packet parsed from an incoming UDP datagram.
    void rtpPacketReceived(const core::network::RtpPacket& packet, size_t wireBytes, uint64_t arrivalTimeUs);

private slots:
    /// Drains all pending UDP datagrams from socket buffer.
    void onReadyRead();

private:
    /// Checks whether incoming packet sender matches optional server IP filter.
    [[nodiscard]] auto matchesAllowedSender(const QHostAddress& sender) const noexcept -> bool;

    /// Returns monotonic steady-clock arrival timestamp in microseconds.
    [[nodiscard]] static auto currentSteadyUs() noexcept -> uint64_t;

    UdpReceiverConfig m_config{};
    QHostAddress m_allowedSender{};
    std::unique_ptr<QUdpSocket> m_socket{nullptr};
};

} // namespace core::network
