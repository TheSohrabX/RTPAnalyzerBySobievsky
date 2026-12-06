#include "RtpStatsTracker.h"

#include <algorithm>
#include <cmath>

namespace core::network {

namespace {

constexpr uint16_t kMaxDropout = 3000;
constexpr uint16_t kMaxMisorder = 100;
constexpr size_t kMaxRecentSeqCache = 2048;
constexpr uint64_t kRateWindowUs = 1'000'000ULL;

} // namespace

/// Constructs tracker with initial RTP clock rate in Hz.
RtpStatsTracker::RtpStatsTracker(uint32_t defaultClockRateHz)
    : m_defaultClockRateHz{defaultClockRateHz}, m_clockRateHz{defaultClockRateHz} {
}

/// Resets all sequence, loss, jitter, and window counters.
void RtpStatsTracker::reset() noexcept {
    m_initialized = false;
    m_ssrc = 0;
    m_payloadType = 0;
    m_clockRateHz = m_defaultClockRateHz;
    m_baseSeq = 0;
    m_maxSeq = 0;
    m_cycles = 0;
    m_received = 0;
    m_bytesReceived = 0;
    m_outOfOrder = 0;
    m_duplicates = 0;
    m_expectedPrior = 0;
    m_receivedPrior = 0;
    m_hasTransit = false;
    m_jitterTicks = 0.0;
    m_recentSeqs.clear();
    m_recentSeqOrder.clear();
    m_rateWindow.clear();
}

/// Maps known project payload types (96, 97, 98, 0) to RFC clock rates.
auto RtpStatsTracker::clockRateForPayloadType(uint8_t payloadType, uint32_t fallbackHz) noexcept -> uint32_t {
    if (payloadType == 96 || payloadType == 97) {
        return 90000;
    }

    if (payloadType == 98) {
        return 48000;
    }

    if (payloadType == 0) {
        return 8000;
    }

    return fallbackHz;
}

/// Records an incoming RTP packet arriving at steady arrivalTimeUs.
void RtpStatsTracker::recordPacket(const RtpPacket& packet, size_t wireBytes, uint64_t arrivalTimeUs) {
    const uint32_t nextClock = clockRateForPayloadType(packet.payloadType(), m_defaultClockRateHz);

    if (m_initialized && packet.ssrc() != m_ssrc) {
        reset();
    }

    if (m_initialized && nextClock != m_clockRateHz) {
        m_hasTransit = false;
        m_jitterTicks = 0.0;
    }

    m_ssrc = packet.ssrc();
    m_payloadType = packet.payloadType();
    m_clockRateHz = nextClock;
    updateSequenceState(packet.sequenceNumber());
    updateJitter(packet.timestamp(), arrivalTimeUs);
    m_bytesReceived += wireBytes;
    m_rateWindow.push_back(RateSample{arrivalTimeUs, wireBytes});
    pruneRateWindow(arrivalTimeUs);
}

/// Updates 32-bit extended sequence number, reordering, and duplicate counts.
void RtpStatsTracker::updateSequenceState(uint16_t seq) {
    if (!m_initialized) {
        m_initialized = true;
        m_baseSeq = seq;
        m_maxSeq = seq;
        m_cycles = 0;
    }

    const uint16_t udelta = static_cast<uint16_t>(seq - m_maxSeq);
    uint32_t extSeq = m_cycles + seq;

    if (udelta > 0 && udelta < kMaxDropout) {
        if (seq < m_maxSeq) {
            m_cycles += 0x10000U;
        }

        m_maxSeq = seq;
        extSeq = m_cycles + seq;
    } else if (udelta >= static_cast<uint16_t>(0x10000U - kMaxMisorder)) {
        extSeq = (seq > m_maxSeq && m_cycles >= 0x10000U) ? (m_cycles - 0x10000U + seq) : (m_cycles + seq);
        ++m_outOfOrder;
    }

    if (m_recentSeqs.contains(extSeq)) {
        ++m_duplicates;
        return;
    }

    ++m_received;
    m_recentSeqs.insert(extSeq);
    m_recentSeqOrder.push_back(extSeq);

    if (m_recentSeqOrder.size() > kMaxRecentSeqCache) {
        m_recentSeqs.erase(m_recentSeqOrder.front());
        m_recentSeqOrder.pop_front();
    }
}

/// Updates RFC 3550 smoothed interarrival jitter estimate.
void RtpStatsTracker::updateJitter(uint32_t rtpTimestamp, uint64_t arrivalTimeUs) noexcept {
    const int64_t arrivalTicks = static_cast<int64_t>((arrivalTimeUs * m_clockRateHz) / 1'000'000ULL);
    const int64_t transit = arrivalTicks - static_cast<int64_t>(rtpTimestamp);

    if (!m_hasTransit) {
        m_lastTransitTicks = transit;
        m_hasTransit = true;
        return;
    }

    const double diff = std::abs(static_cast<double>(transit - m_lastTransitTicks));
    m_lastTransitTicks = transit;
    m_jitterTicks += (diff - m_jitterTicks) / 16.0;
}

/// Prunes sliding-window rate samples older than one second.
void RtpStatsTracker::pruneRateWindow(uint64_t nowUs) const {
    while (!m_rateWindow.empty() && nowUs >= m_rateWindow.front().arrivalUs &&
           (nowUs - m_rateWindow.front().arrivalUs) > kRateWindowUs) {
        m_rateWindow.pop_front();
    }
}

/// Computes expected total packet count from base to highest extended seq.
auto RtpStatsTracker::expectedPackets() const noexcept -> uint64_t {
    if (!m_initialized) {
        return 0;
    }

    const uint32_t extendedMax = m_cycles + m_maxSeq;
    return static_cast<uint64_t>(extendedMax - m_baseSeq) + 1ULL;
}

/// Returns current stream statistics snapshot evaluated at nowUs.
auto RtpStatsTracker::snapshot(uint64_t nowUs) const -> RtpStreamStats {
    pruneRateWindow(nowUs);
    size_t windowBytes = 0;

    for (const auto& sample : m_rateWindow) {
        windowBytes += sample.wireBytes;
    }

    const uint64_t expected = expectedPackets();
    const int64_t lost = static_cast<int64_t>(expected) - static_cast<int64_t>(m_received);
    const double lossPct = (expected > 0 && lost > 0) ? (static_cast<double>(lost) * 100.0) / expected : 0.0;
    const double clockMs = (m_clockRateHz > 0) ? (static_cast<double>(m_clockRateHz) / 1000.0) : 90.0;

    return RtpStreamStats{
        .ssrc = m_ssrc,
        .payloadType = m_payloadType,
        .clockRateHz = m_clockRateHz,
        .packetsReceived = m_received,
        .bytesReceived = m_bytesReceived,
        .cumulativeLost = lost,
        .packetLossPercent = lossPct,
        .interarrivalJitterMs = m_jitterTicks / clockMs,
        .interarrivalJitterTicks = static_cast<uint32_t>(m_jitterTicks),
        .extendedHighestSeq = m_cycles + m_maxSeq,
        .outOfOrderCount = m_outOfOrder,
        .duplicateCount = m_duplicates,
        .throughputKbps = static_cast<double>(windowBytes * 8) / 1000.0,
        .packetRatePps = static_cast<double>(m_rateWindow.size())
    };
}

/// Builds an RFC 3550 RTCP Receiver Report block and advances interval baseline.
auto RtpStatsTracker::buildRtcpReportBlock(uint32_t lastSrTimestamp, uint32_t delaySinceLastSr) -> RtcpReportBlock {
    const uint64_t expected = expectedPackets();
    const uint64_t expectedInterval = (expected >= m_expectedPrior) ? (expected - m_expectedPrior) : 0;
    const uint64_t receivedInterval = (m_received >= m_receivedPrior) ? (m_received - m_receivedPrior) : 0;
    m_expectedPrior = expected;
    m_receivedPrior = m_received;
    const int64_t lostInterval = static_cast<int64_t>(expectedInterval) - static_cast<int64_t>(receivedInterval);
    uint8_t fractionLost = 0;

    if (expectedInterval > 0 && lostInterval > 0) {
        fractionLost = static_cast<uint8_t>(std::min<uint64_t>(255, (static_cast<uint64_t>(lostInterval) << 8) /
                                                                        expectedInterval));
    }

    const int64_t cumLost = std::clamp<int64_t>(static_cast<int64_t>(expected) - static_cast<int64_t>(m_received),
                                                -8'388'608, 8'388'607);

    return RtcpReportBlock{
        .ssrc = m_ssrc,
        .fractionLost = fractionLost,
        .cumulativeLost = static_cast<int32_t>(cumLost),
        .highestSeqNum = m_cycles + m_maxSeq,
        .interarrivalJitter = static_cast<uint32_t>(m_jitterTicks),
        .lastSrTimestamp = lastSrTimestamp,
        .delaySinceLastSr = delaySinceLastSr
    };
}

} // namespace core::network
