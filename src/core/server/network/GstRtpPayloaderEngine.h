#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include "RtpPacket.h"

namespace core::network {

/// Parameter bundle for constructing a GStreamer RTP payloader engine.
struct GstPayloaderParams {
    std::string payloaderChain{};
    std::string inputCaps{};
    uint8_t payloadType{96};
    uint32_t ssrc{0x10203040};
};

/// Engine executing GStreamer RTP payloading pipelines.
class GstRtpPayloaderEngine {
public:
    /// Constructs engine with payloader element and RTP clock configuration.
    explicit GstRtpPayloaderEngine(GstPayloaderParams params);

    /// Destructor stops pipeline and releases all GStreamer references.
    ~GstRtpPayloaderEngine();

    /// Encapsulates raw codec payload bytes into standard RTP datagram packets.
    auto packetize(const uint8_t* data, size_t size, uint64_t ptsUs) -> std::vector<RtpPacket>;

    /// Dynamically updates RTP payload type (PT) on the live pipeline.
    void updatePayloadType(uint8_t pt);

    /// Dynamically updates SSRC on the live pipeline.
    void updateSsrc(uint32_t ssrc);

    /// Checks if engine is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer element chain from configured parameters.
    void buildPipeline(const GstPayloaderParams& params);

    /// Releases all GStreamer object references cleanly.
    void tearDownPipeline();

    /// Drains all available RTP packets from appsink.
    void pullRtpPackets(std::vector<RtpPacket>& packets);

    /// Extracts raw bytes from GStreamer sample.
    [[nodiscard]] static auto extractSampleBytes(GstSample* sample) -> std::vector<uint8_t>;

    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    GstElement* m_payloaderElement{nullptr};
    bool m_operational{false};
};

} // namespace core::network
