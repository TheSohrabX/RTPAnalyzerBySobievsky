#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "IJitterBuffer.h"

namespace core::network {

/// Pure C++ sequence-reordering RTP jitter buffer with live sizing and telemetry.
class JitterBufferStage final : public IJitterBuffer {
public:
    /// Constructs jitter buffer with given timing and capacity configuration.
    explicit JitterBufferStage(JitterBufferConfig config = {});

    /// Inserts an incoming RTP packet with its arrival time in microseconds.
    void push(RtpPacket packet, uint64_t arrivalTimeUs) override;

    /// Releases all buffered packets whose playout deadline has arrived by nowUs.
    [[nodiscard]] auto popReady(uint64_t nowUs) -> std::vector<RtpPacket> override;

    /// Dynamically resizes target buffer latency in milliseconds at runtime.
    void setTargetLatencyMs(uint32_t latencyMs) noexcept override;

    /// Configures whether old-codec packets are flushed when payload type changes.
    void setFlushOnPayloadTypeChange(bool enabled) noexcept override;

    /// Clears queued packets and resets buffer counters.
    void reset() noexcept override;

    /// Returns current live occupancy, underflow, and drop statistics at nowUs.
    [[nodiscard]] auto stats(uint64_t nowUs) const noexcept -> JitterBufferStats override;

private:
    struct BufferedPacket {
        RtpPacket packet{};
        uint64_t arrivalTimeUs{0};
        uint64_t playoutTimeUs{0};
    };

    /// Extends 16-bit sequence number into monotonic 32-bit sequence space.
    [[nodiscard]] auto extendSequence(uint16_t seq) noexcept -> uint32_t;

    /// Handles mid-stream payload type change and optional stale-packet flush.
    void handlePayloadTypeTransition(const RtpPacket& packet, uint64_t arrivalTimeUs);

    /// Computes scheduled playout timestamp for a newly arrived packet.
    [[nodiscard]] auto computePlayoutTimeUs(uint32_t rtpTimestamp, uint64_t arrivalTimeUs) noexcept -> uint64_t;

    /// Enforces capacity ceiling by evicting the oldest queued packet if full.
    void enforceCapacityLimit();

    /// Records buffer underflow when playout deadline passes with empty queue.
    void checkUnderflow(uint64_t nowUs) noexcept;

    JitterBufferConfig m_config{};
    std::map<uint32_t, BufferedPacket> m_queue{};

    bool m_initialized{false};
    bool m_hasPlayoutStarted{false};
    uint32_t m_activeSsrc{0};
    uint8_t m_activePayloadType{0};
    uint32_t m_clockRateHz{90000};

    uint16_t m_maxSeq{0};
    uint32_t m_cycles{0};
    uint32_t m_highestInsertedSeq{0};
    uint32_t m_nextPlayoutSeq{0};

    uint64_t m_baseArrivalUs{0};
    uint32_t m_baseRtpTs{0};
    uint64_t m_lastReleaseTimeUs{0};

    uint64_t m_releasedPackets{0};
    uint64_t m_droppedLatePackets{0};
    uint64_t m_droppedOverflowPackets{0};
    uint64_t m_underflowCount{0};
    uint64_t m_reorderedPackets{0};
    uint64_t m_flushedOnSwitchPackets{0};
};

} // namespace core::network
