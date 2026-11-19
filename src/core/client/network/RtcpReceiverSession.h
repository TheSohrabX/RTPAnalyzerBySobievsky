#pragma once

#include <chrono>
#include <cstdint>
#include <memory>

#include <QHostAddress>
#include <QObject>
#include <QUdpSocket>

#include "RtcpPacket.h"

namespace core::network {

/// Configuration for client-side RTCP reception and report transmission.
struct RtcpReceiverConfig {
    uint32_t receiverSsrc{654321};
    quint16 listenPort{5005};
};

/// Client-side RTCP session responsible for receiving Sender Reports (SR) and generating Receiver Reports (RR).
class RtcpReceiverSession : public QObject {
    Q_OBJECT

public:
    /// Constructs client RTCP receiver session.
    explicit RtcpReceiverSession(RtcpReceiverConfig config, QObject* parent = nullptr);

    /// Destructor stops listening.
    ~RtcpReceiverSession() override;

    /// Starts listening for RTCP packets on configured UDP port.
    auto start() -> bool;

    /// Stops listening and releases socket.
    void stop();

    /// Sends an RTCP Receiver Report (RR) with latest reception statistics back to server.
    void sendReceiverReport(const QHostAddress& serverAddress, quint16 serverPort, const RtcpReportBlock& reportBlock);

signals:
    /// Emitted when an RTCP Sender Report is received from streaming server.
    void senderReportReceived(const RtcpSenderReport& sr);

private slots:
    /// Reads incoming RTCP Sender Reports.
    void onReadyRead();

private:
    RtcpReceiverConfig m_config{};
    std::unique_ptr<QUdpSocket> m_socket{nullptr};
};

} // namespace core::network
