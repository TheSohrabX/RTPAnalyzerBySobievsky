#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <gst/app/gstappsink.h>

#include "RtpPacket.h"

namespace core::network {

/// Engine executing GStreamer RTP payloading pipelines.
class GstRtpPayloaderEngine {
public:
    /// Constructs engine with payloader element and RTP clock configuration.
    GstRtpPayloaderEngine(const char* payloaderElement, const char* inputCapsStr, uint8_t pt, uint32_t ssrc);

    /// Destructor.
    ~GstRtpPayloaderEngine();

    /// Encapsulates raw codec payload bytes into standard RTP datagram packets.
    auto packetize(const uint8_t* data, size_t size, uint64_t ptsUs) -> std::vector<RtpPacket>;

    /// Dynamically updates RTP payload type (PT) on the live pipeline.
    void updatePayloadType(uint8_t pt);

    /// Dynamically updates SSRC.
    void updateSsrc(uint32_t ssrc);

    /// Checks if engine is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer element chain.
    void buildPipeline(const char* payloader, const char* capsStr, uint8_t pt, uint32_t ssrc);

    /// Drains all available RTP packets from appsink.
    void pullRtpPackets(std::vector<RtpPacket>& packets);

    /// Extracts raw bytes from GStreamer sample.
    static auto extractSampleBytes(GstSample* sample) -> std::vector<uint8_t>;

    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    GstElement* m_payloaderElement{nullptr};
    bool m_operational{false};
};

} // namespace core::network
