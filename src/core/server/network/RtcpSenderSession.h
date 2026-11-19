#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

#include <QHostAddress>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

#include "RtcpPacket.h"

namespace core::network {

/// Configuration for periodic RTCP Sender Report transmission.
struct RtcpSenderConfig {
    uint32_t ssrc{123456};
    QString destinationHost{"127.0.0.1"};
    quint16 destinationPort{5005};
    int intervalMs{1000};
};

/// Server-side RTCP session responsible for periodically transmitting Sender Reports (SR).
class RtcpSenderSession : public QObject {
    Q_OBJECT

public:
    /// Constructs RTCP sender session with configuration.
    explicit RtcpSenderSession(RtcpSenderConfig config, QObject* parent = nullptr);

    /// Destructor stops timer and releases socket.
    ~RtcpSenderSession() override;

    /// Starts periodic RTCP Sender Report transmission.
    auto start() -> bool;

    /// Stops transmission.
    void stop();

    /// Updates current RTP stream stats to be included in next SR.
    void updateStreamStats(uint32_t rtpTimestamp, uint32_t packetCount, uint32_t octetCount) noexcept;

    /// Sends an RTCP Sender Report immediately.
    void sendSenderReport();

signals:
    /// Emitted when an RTCP Receiver Report is received from a client.
    void receiverReportReceived(const RtcpReceiverReport& rr);

private slots:
    /// Reads incoming RTCP feedback (Receiver Reports) from clients.
    void onReadyRead();

private:
    /// Returns 64-bit NTP timestamp (high 32 MSW, low 32 LSW).
    static auto currentNtpTimestamp() -> std::pair<uint32_t, uint32_t>;

    RtcpSenderConfig m_config{};
    std::unique_ptr<QUdpSocket> m_socket{nullptr};
    std::unique_ptr<QTimer> m_timer{nullptr};

    uint32_t m_currentRtpTimestamp{0};
    uint32_t m_packetCount{0};
    uint32_t m_octetCount{0};
};

} // namespace core::network
