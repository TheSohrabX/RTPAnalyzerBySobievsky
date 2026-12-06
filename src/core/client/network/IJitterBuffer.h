#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "RtpPacket.h"

namespace core::network {

/// Configuration parameters for a client-side RTP jitter buffer.
struct JitterBufferConfig {
    uint32_t targetLatencyMs{100};
    uint32_t clockRateHz{90000};
    uint32_t frameIntervalMs{33};
    size_t maxCapacityPackets{512};
    bool flushOnPayloadTypeChange{true};
};

/// Real-time observability metrics exposed by a jitter buffer instance.
struct JitterBufferStats {
    size_t queuedPackets{0};
    double occupancyMs{0.0};
    double occupancyPercent{0.0};
    uint32_t targetLatencyMs{100};
    uint64_t releasedPackets{0};
    uint64_t droppedLatePackets{0};
    uint64_t droppedOverflowPackets{0};
    uint64_t underflowCount{0};
    uint64_t reorderedPackets{0};
    uint64_t flushedOnSwitchPackets{0};
};

/// Abstract Strategy interface for client-side RTP jitter buffers.
class IJitterBuffer {
public:
    /// Virtual destructor.
    virtual ~IJitterBuffer() = default;

    /// Inserts an incoming RTP packet with its arrival time in microseconds.
    virtual void push(RtpPacket packet, uint64_t arrivalTimeUs) = 0;

    /// Releases all buffered packets whose playout deadline has arrived by nowUs.
    [[nodiscard]] virtual auto popReady(uint64_t nowUs) -> std::vector<RtpPacket> = 0;

    /// Dynamically resizes target buffer latency in milliseconds at runtime.
    virtual void setTargetLatencyMs(uint32_t latencyMs) noexcept = 0;

    /// Configures whether old-codec packets are flushed when payload type changes.
    virtual void setFlushOnPayloadTypeChange(bool enabled) noexcept = 0;

    /// Clears queued packets and resets buffer counters.
    virtual void reset() noexcept = 0;

    /// Returns current live occupancy, underflow, and drop statistics at nowUs.
    [[nodiscard]] virtual auto stats(uint64_t nowUs) const noexcept -> JitterBufferStats = 0;
};

} // namespace core::network
