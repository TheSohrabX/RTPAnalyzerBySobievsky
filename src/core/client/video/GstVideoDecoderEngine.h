#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>

#include "RawVideoFrame.h"
#include "RtpPacket.h"

namespace core::video {

/// Parameter bundle for constructing a GStreamer RTP video decoder pipeline.
struct GstVideoDecoderParams {
    std::string inputCaps{};
    std::string depayDecodeChain{};
};

/// RAII GStreamer RTP video depayloader and decoder supporting dynamic resolution.
class GstVideoDecoderEngine {
public:
    /// Constructs decoder engine with RTP caps and depay/decode element chain.
    explicit GstVideoDecoderEngine(GstVideoDecoderParams params);

    /// Destructor stops pipeline and releases all GStreamer handles.
    ~GstVideoDecoderEngine();

    /// Pushes one RTP packet into appsrc and pulls an RGBA RawVideoFrame if ready.
    auto decodeRtpPacket(const core::network::RtpPacket& packet) -> std::optional<RawVideoFrame>;

    /// Returns true if the GStreamer pipeline initialized cleanly.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Builds GStreamer pipeline from parameters.
    void buildPipeline(const GstVideoDecoderParams& params);

    /// Stops pipeline and releases all GStreamer references safely.
    void tearDownPipeline();

    /// Extracts tightly-packed RGBA frame and dynamic dimensions from GstSample.
    [[nodiscard]] static auto extractRawFrame(GstSample* sample) -> std::optional<RawVideoFrame>;

    GstElement* m_pipeline{nullptr};
    GstAppSrc* m_appSrc{nullptr};
    GstAppSink* m_appSink{nullptr};
    bool m_operational{false};
};

} // namespace core::video
