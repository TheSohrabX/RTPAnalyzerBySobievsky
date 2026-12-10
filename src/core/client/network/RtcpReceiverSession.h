#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

#include <QHostAddress>
#include <QObject>
#include <QString>
#include <QUdpSocket>

#include "RtcpPacket.h"

namespace core::network {

/// Configuration for client-side RTCP reception and report transmission.
struct RtcpReceiverConfig {
    uint32_t receiverSsrc{654321};
    quint16 listenPort{5005};
    QString allowedSenderHost{};
};

/// Client-side RTCP session receiving SRs, sending RRs, and anchoring E2E latency.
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

    /// Sends an RTCP Receiver Report (RR) to an explicit server endpoint.
    void sendReceiverReport(const QHostAddress& serverAddress, quint16 serverPort, const RtcpReportBlock& reportBlock);

    /// Sends an RTCP Receiver Report back to the last learned SR sender endpoint.
    auto sendAutoReceiverReport(const RtcpReportBlock& reportBlock) -> bool;

    /// Returns compact 32-bit LSR field from the latest received Sender Report.
    [[nodiscard]] auto lastSrCompactNtp() const noexcept -> uint32_t;

    /// Computes RFC 3550 DLSR (1/65536 s units) elapsed since last received SR.
    [[nodiscard]] auto delaySinceLastSr() const noexcept -> uint32_t;

    /// Estimates end-to-end latency in ms from SR NTP-to-RTP anchor for frameRtpTs.
    [[nodiscard]] auto estimateEndToEndLatencyMs(uint32_t frameRtpTs, uint32_t clockRateHz) const noexcept
        -> std::optional<double>;

    /// Returns true once at least one Sender Report has been received.
    [[nodiscard]] auto hasSenderAnchor() const noexcept -> bool;

    /// Returns total number of Sender Reports received during this session.
    [[nodiscard]] auto senderReportsReceived() const noexcept -> uint64_t;

    /// Returns total number of Receiver Reports transmitted during this session.
    [[nodiscard]] auto receiverReportsSent() const noexcept -> uint64_t;

signals:
    /// Emitted when an RTCP Sender Report is received from streaming server.
    void senderReportReceived(const RtcpSenderReport& sr);

private slots:
    /// Reads incoming RTCP Sender Reports and records sender address/timing anchor.
    void onReadyRead();

private:
    /// Checks whether incoming RTCP sender matches optional server IP filter.
    [[nodiscard]] auto matchesAllowedSender(const QHostAddress& sender) const noexcept -> bool;

    /// Converts 64-bit NTP timestamp to Unix epoch microseconds.
    [[nodiscard]] static auto ntpToWallTimeUs(uint32_t ntpMsw, uint32_t ntpLsw) noexcept -> uint64_t;

    /// Returns current system wall clock in microseconds since Unix epoch.
    [[nodiscard]] static auto currentWallTimeUs() noexcept -> uint64_t;

    /// Returns current monotonic steady clock in microseconds.
    [[nodiscard]] static auto currentSteadyUs() noexcept -> uint64_t;

    RtcpReceiverConfig m_config{};
    QHostAddress m_allowedSender{};
    std::unique_ptr<QUdpSocket> m_socket{nullptr};

    QHostAddress m_lastSenderAddress{};
    quint16 m_lastSenderPort{0};
    bool m_hasSenderEndpoint{false};

    uint32_t m_lastSrCompactNtp{0};
    uint64_t m_lastSrArrivalSteadyUs{0};
    uint64_t m_srWallTimeUs{0};
    uint32_t m_srRtpTimestamp{0};
    bool m_hasSrAnchor{false};

    uint64_t m_srReceivedCount{0};
    uint64_t m_rrSentCount{0};
};

} // namespace core::network
