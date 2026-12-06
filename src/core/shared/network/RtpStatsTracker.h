#pragma once

#include <cstdint>
#include <deque>
#include <unordered_set>

#include "RtcpPacket.h"
#include "RtpPacket.h"

namespace core::network {

/// Snapshot of RFC 3550 reception metrics for one RTP stream.
struct RtpStreamStats {
    uint32_t ssrc{0};
    uint8_t payloadType{0};
    uint32_t clockRateHz{90000};
    uint64_t packetsReceived{0};
    uint64_t bytesReceived{0};
    int64_t cumulativeLost{0};
    double packetLossPercent{0.0};
    double interarrivalJitterMs{0.0};
    uint32_t interarrivalJitterTicks{0};
    uint32_t extendedHighestSeq{0};
    uint64_t outOfOrderCount{0};
    uint64_t duplicateCount{0};
    double throughputKbps{0.0};
    double packetRatePps{0.0};
};

/// Pure C++ RFC 3550 Appendix A.1/A.8 RTP sequence, loss, jitter, and rate tracker.
class RtpStatsTracker {
public:
    /// Constructs tracker with initial RTP clock rate in Hz.
    explicit RtpStatsTracker(uint32_t defaultClockRateHz = 90000);

    /// Records an incoming RTP packet arriving at steady arrivalTimeUs.
    void recordPacket(const RtpPacket& packet, size_t wireBytes, uint64_t arrivalTimeUs);

    /// Returns current stream statistics snapshot evaluated at nowUs.
    [[nodiscard]] auto snapshot(uint64_t nowUs) const -> RtpStreamStats;

    /// Builds an RFC 3550 RTCP Receiver Report block and advances interval baseline.
    [[nodiscard]] auto buildRtcpReportBlock(uint32_t lastSrTimestamp, uint32_t delaySinceLastSr) -> RtcpReportBlock;

    /// Resets all sequence, loss, jitter, and window counters.
    void reset() noexcept;

    /// Maps known project payload types (96, 97, 98, 0) to RFC clock rates.
    [[nodiscard]] static auto clockRateForPayloadType(uint8_t payloadType, uint32_t fallbackHz) noexcept -> uint32_t;

private:
    /// Updates 32-bit extended sequence number, reordering, and duplicate counts.
    void updateSequenceState(uint16_t seq);

    /// Updates RFC 3550 smoothed interarrival jitter estimate.
    void updateJitter(uint32_t rtpTimestamp, uint64_t arrivalTimeUs) noexcept;

    /// Prunes sliding-window rate samples older than one second.
    void pruneRateWindow(uint64_t nowUs) const;

    /// Computes expected total packet count from base to highest extended seq.
    [[nodiscard]] auto expectedPackets() const noexcept -> uint64_t;

    struct RateSample {
        uint64_t arrivalUs{0};
        size_t wireBytes{0};
    };

    uint32_t m_defaultClockRateHz{90000};
    uint32_t m_clockRateHz{90000};
    uint32_t m_ssrc{0};
    uint8_t m_payloadType{0};
    bool m_initialized{false};

    uint16_t m_baseSeq{0};
    uint16_t m_maxSeq{0};
    uint32_t m_cycles{0};
    uint64_t m_received{0};
    uint64_t m_bytesReceived{0};
    uint64_t m_outOfOrder{0};
    uint64_t m_duplicates{0};

    uint64_t m_expectedPrior{0};
    uint64_t m_receivedPrior{0};
    int64_t m_lastTransitTicks{0};
    bool m_hasTransit{false};
    double m_jitterTicks{0.0};

    std::unordered_set<uint32_t> m_recentSeqs{};
    std::deque<uint32_t> m_recentSeqOrder{};
    mutable std::deque<RateSample> m_rateWindow{};
};

} // namespace core::network
