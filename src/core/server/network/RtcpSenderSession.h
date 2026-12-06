#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <utility>

#include <QHostAddress>
#include <QObject>
#include <QString>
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
    uint32_t clockRateHz{90000};
};

/// Parsed client feedback summary extracted from an incoming RTCP Receiver Report.
struct RtcpFeedbackMetrics {
    double fractionLostPercent{0.0};
    int32_t cumulativeLost{0};
    double interarrivalJitterMs{0.0};
    double roundTripTimeMs{0.0};
};

/// Server-side RTCP session responsible for periodic SR transmission and RR reception.
class RtcpSenderSession : public QObject {
    Q_OBJECT

public:
    /// Constructs RTCP sender session with configuration.
    explicit RtcpSenderSession(RtcpSenderConfig config, QObject* parent = nullptr);

    /// Destructor stops timer and releases socket.
    ~RtcpSenderSession() override;

    /// Starts periodic RTCP Sender Report transmission.
    auto start() -> bool;

    /// Stops transmission and releases network socket.
    void stop();

    /// Updates latest RTP stream anchor and counters for subsequent Sender Reports.
    void updateStreamStats(uint32_t rtpTimestamp, uint32_t packetCount, uint32_t octetCount) noexcept;

    /// Updates RTP clock rate used to extrapolate SR timestamps and jitter conversion.
    void setClockRate(uint32_t clockRateHz) noexcept;

    /// Sends an RTCP Sender Report immediately.
    void sendSenderReport();

    /// Returns bound local UDP port for RTCP feedback reception.
    [[nodiscard]] auto localPort() const noexcept -> quint16;

signals:
    /// Emitted when an RTCP Receiver Report is received from a client.
    void receiverReportReceived(const RtcpReceiverReport& rr);

    /// Emitted with computed loss, jitter, and RTT metrics from an incoming RR.
    void feedbackReceived(const RtcpFeedbackMetrics& feedback);

private slots:
    /// Reads incoming RTCP Receiver Reports from clients.
    void onReadyRead();

private:
    /// Returns current system clock timestamp in microseconds since Unix epoch.
    [[nodiscard]] static auto currentWallTimeUs() noexcept -> uint64_t;

    /// Converts Unix epoch microseconds to 64-bit NTP timestamp (MSW, LSW).
    [[nodiscard]] static auto wallTimeUsToNtp(uint64_t wallTimeUs) noexcept -> std::pair<uint32_t, uint32_t>;

    /// Extrapolates exact RTP timestamp aligned to the provided wall clock instant.
    [[nodiscard]] auto extrapolatedRtpTimestamp(uint64_t wallTimeUs) const noexcept -> uint32_t;

    /// Computes RFC 3550 RTT and loss summary from a received report block.
    [[nodiscard]] auto buildFeedbackMetrics(const RtcpReportBlock& rb, uint64_t nowWallUs) const noexcept
        -> RtcpFeedbackMetrics;

    RtcpSenderConfig m_config{};
    std::unique_ptr<QUdpSocket> m_socket{nullptr};
    std::unique_ptr<QTimer> m_timer{nullptr};

    uint32_t m_currentRtpTimestamp{0};
    uint64_t m_anchorWallTimeUs{0};
    bool m_hasAnchor{false};
    uint32_t m_packetCount{0};
    uint32_t m_octetCount{0};
};

} // namespace core::network
