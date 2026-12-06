#include "JitterBufferStage.h"

#include <algorithm>
#include <cmath>

#include "RtpStatsTracker.h"

namespace core::network {

namespace {

constexpr uint16_t kMaxMisorderWindow = 1000;
constexpr int64_t kMaxTimestampJumpUs = 5'000'000LL;

} // namespace

/// Constructs jitter buffer with given timing and capacity configuration.
JitterBufferStage::JitterBufferStage(JitterBufferConfig config)
    : m_config{config}, m_clockRateHz{config.clockRateHz} {
}

/// Clears queued packets and resets buffer counters.
void JitterBufferStage::reset() noexcept {
    m_queue.clear();
    m_initialized = false;
    m_hasPlayoutStarted = false;
    m_activeSsrc = 0;
    m_activePayloadType = 0;
    m_clockRateHz = m_config.clockRateHz;
    m_maxSeq = 0;
    m_cycles = 0;
    m_highestInsertedSeq = 0;
    m_nextPlayoutSeq = 0;
    m_baseArrivalUs = 0;
    m_baseRtpTs = 0;
    m_lastReleaseTimeUs = 0;
    m_releasedPackets = 0;
    m_droppedLatePackets = 0;
    m_droppedOverflowPackets = 0;
    m_underflowCount = 0;
    m_reorderedPackets = 0;
    m_flushedOnSwitchPackets = 0;
}

/// Dynamically resizes target buffer latency in milliseconds at runtime.
void JitterBufferStage::setTargetLatencyMs(uint32_t latencyMs) noexcept {
    const int64_t deltaUs = (static_cast<int64_t>(latencyMs) - static_cast<int64_t>(m_config.targetLatencyMs)) * 1000LL;
    m_config.targetLatencyMs = latencyMs;

    for (auto& [seq, entry] : m_queue) {
        const int64_t adjusted = static_cast<int64_t>(entry.playoutTimeUs) + deltaUs;
        entry.playoutTimeUs = (adjusted > 0) ? static_cast<uint64_t>(adjusted) : 0ULL;
    }
}

/// Configures whether old-codec packets are flushed when payload type changes.
void JitterBufferStage::setFlushOnPayloadTypeChange(bool enabled) noexcept {
    m_config.flushOnPayloadTypeChange = enabled;
}

/// Extends 16-bit sequence number into monotonic 32-bit sequence space.
auto JitterBufferStage::extendSequence(uint16_t seq) noexcept -> uint32_t {
    const uint16_t forwardDelta = static_cast<uint16_t>(seq - m_maxSeq);

    if (forwardDelta > 0 && forwardDelta < 0x8000U) {
        if (seq < m_maxSeq) {
            m_cycles += 0x10000U;
        }

        m_maxSeq = seq;
        return m_cycles + seq;
    }

    if (forwardDelta >= static_cast<uint16_t>(0x10000U - kMaxMisorderWindow) && seq > m_maxSeq && m_cycles >= 0x10000U) {
        return (m_cycles - 0x10000U) + seq;
    }

    return m_cycles + seq;
}

/// Handles mid-stream payload type change and optional stale-packet flush.
void JitterBufferStage::handlePayloadTypeTransition(const RtpPacket& packet, uint64_t arrivalTimeUs) {
    m_activePayloadType = packet.payloadType();
    m_clockRateHz = RtpStatsTracker::clockRateForPayloadType(packet.payloadType(), m_config.clockRateHz);
    m_baseArrivalUs = arrivalTimeUs;
    m_baseRtpTs = packet.timestamp();

    if (m_config.flushOnPayloadTypeChange && !m_queue.empty()) {
        m_flushedOnSwitchPackets += m_queue.size();
        m_queue.clear();
        m_hasPlayoutStarted = false;
    }
}

/// Computes scheduled playout timestamp for a newly arrived packet.
auto JitterBufferStage::computePlayoutTimeUs(uint32_t rtpTimestamp, uint64_t arrivalTimeUs) noexcept -> uint64_t {
    const int32_t tsDelta = static_cast<int32_t>(rtpTimestamp - m_baseRtpTs);
    const uint32_t clk = (m_clockRateHz > 0) ? m_clockRateHz : 90000U;
    int64_t mediaOffsetUs = (static_cast<int64_t>(tsDelta) * 1'000'000LL) / static_cast<int64_t>(clk);

    if (std::abs(mediaOffsetUs) > kMaxTimestampJumpUs) {
        m_baseArrivalUs = arrivalTimeUs;
        m_baseRtpTs = rtpTimestamp;
        mediaOffsetUs = 0;
    }

    const int64_t scheduled = static_cast<int64_t>(m_baseArrivalUs) + mediaOffsetUs +
                              (static_cast<int64_t>(m_config.targetLatencyMs) * 1000LL);

    return (scheduled > 0) ? static_cast<uint64_t>(scheduled) : arrivalTimeUs;
}

/// Enforces capacity ceiling by evicting the oldest queued packet if full.
void JitterBufferStage::enforceCapacityLimit() {
    while (m_queue.size() >= m_config.maxCapacityPackets && !m_queue.empty()) {
        m_queue.erase(m_queue.begin());
        ++m_droppedOverflowPackets;
    }
}

/// Inserts an incoming RTP packet with its arrival time in microseconds.
void JitterBufferStage::push(RtpPacket packet, uint64_t arrivalTimeUs) {
    if (!m_initialized || packet.ssrc() != m_activeSsrc) {
        reset();
        m_initialized = true;
        m_activeSsrc = packet.ssrc();
        m_activePayloadType = packet.payloadType();
        m_clockRateHz = RtpStatsTracker::clockRateForPayloadType(packet.payloadType(), m_config.clockRateHz);
        m_maxSeq = packet.sequenceNumber();
        m_highestInsertedSeq = packet.sequenceNumber();
        m_nextPlayoutSeq = packet.sequenceNumber();
        m_baseArrivalUs = arrivalTimeUs;
        m_baseRtpTs = packet.timestamp();
    } else if (packet.payloadType() != m_activePayloadType) {
        handlePayloadTypeTransition(packet, arrivalTimeUs);
    }

    const uint32_t extSeq = extendSequence(packet.sequenceNumber());

    if (m_hasPlayoutStarted && extSeq < m_nextPlayoutSeq) {
        ++m_droppedLatePackets;
        return;
    }

    if (extSeq < m_highestInsertedSeq) {
        ++m_reorderedPackets;
    } else {
        m_highestInsertedSeq = extSeq;
    }

    if (m_queue.contains(extSeq)) {
        return;
    }

    enforceCapacityLimit();
    const uint64_t playoutUs = computePlayoutTimeUs(packet.timestamp(), arrivalTimeUs);
    m_queue.emplace(extSeq, BufferedPacket{std::move(packet), arrivalTimeUs, playoutUs});
}

/// Records buffer underflow when playout deadline passes with empty queue.
void JitterBufferStage::checkUnderflow(uint64_t nowUs) noexcept {
    const uint64_t thresholdUs = static_cast<uint64_t>(std::max<uint32_t>(m_config.frameIntervalMs, 20U)) * 1500ULL;

    if (m_hasPlayoutStarted && nowUs > m_lastReleaseTimeUs && (nowUs - m_lastReleaseTimeUs) >= thresholdUs) {
        ++m_underflowCount;
        m_lastReleaseTimeUs = nowUs;
    }
}

/// Releases all buffered packets whose playout deadline has arrived by nowUs.
auto JitterBufferStage::popReady(uint64_t nowUs) -> std::vector<RtpPacket> {
    std::vector<RtpPacket> ready;

    if (!m_initialized) {
        return ready;
    }

    if (m_queue.empty()) {
        checkUnderflow(nowUs);
        return ready;
    }

    while (!m_queue.empty()) {
        auto it = m_queue.begin();

        if (nowUs < it->second.playoutTimeUs) {
            break;
        }

        m_hasPlayoutStarted = true;
        m_nextPlayoutSeq = it->first + 1;
        m_lastReleaseTimeUs = nowUs;
        ++m_releasedPackets;
        ready.push_back(std::move(it->second.packet));
        m_queue.erase(it);
    }

    return ready;
}

/// Returns current live occupancy, underflow, and drop statistics at nowUs.
auto JitterBufferStage::stats(uint64_t nowUs) const noexcept -> JitterBufferStats {
    double occupancyMs = 0.0;

    if (!m_queue.empty()) {
        const uint64_t newestPlayout = m_queue.rbegin()->second.playoutTimeUs;
        const uint64_t oldestPlayout = m_queue.begin()->second.playoutTimeUs;
        const double horizonMs = (newestPlayout > nowUs) ? (static_cast<double>(newestPlayout - nowUs) / 1000.0) : 0.0;
        const double spanMs = (newestPlayout > oldestPlayout)
                                  ? (static_cast<double>(newestPlayout - oldestPlayout) / 1000.0)
                                  : 0.0;

        occupancyMs = std::max(horizonMs, spanMs);
    }

    const double target = static_cast<double>(std::max<uint32_t>(m_config.targetLatencyMs, 1U));
    const double pct = std::clamp((occupancyMs * 100.0) / target, 0.0, 200.0);

    return JitterBufferStats{
        .queuedPackets = m_queue.size(),
        .occupancyMs = occupancyMs,
        .occupancyPercent = pct,
        .targetLatencyMs = m_config.targetLatencyMs,
        .releasedPackets = m_releasedPackets,
        .droppedLatePackets = m_droppedLatePackets,
        .droppedOverflowPackets = m_droppedOverflowPackets,
        .underflowCount = m_underflowCount,
        .reorderedPackets = m_reorderedPackets,
        .flushedOnSwitchPackets = m_flushedOnSwitchPackets
    };
}

} // namespace core::network
