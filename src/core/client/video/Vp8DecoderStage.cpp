#include "Vp8DecoderStage.h"

#include <string>

namespace core::video {

namespace {

/// Builds GStreamer parameters for VP8 RTP depayloading and decoding.
auto makeVp8DecoderParams(uint8_t pt) -> GstVideoDecoderParams {
    return GstVideoDecoderParams{
        .inputCaps = "application/x-rtp,media=video,clock-rate=90000,encoding-name=VP8,payload=" + std::to_string(pt),
        .depayDecodeChain = "rtpvp8depay ! vp8dec threads=4"
    };
}

} // namespace

/// Constructs VP8 decoder stage for specified payload type.
Vp8DecoderStage::Vp8DecoderStage(uint8_t payloadType)
    : m_engine{std::make_unique<GstVideoDecoderEngine>(makeVp8DecoderParams(payloadType))} {
}

/// Destructor.
Vp8DecoderStage::~Vp8DecoderStage() = default;

/// Feeds one VP8 RTP packet and returns decoded RGBA frame when ready.
auto Vp8DecoderStage::process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> {
    if (!m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const uint32_t ts = packet.timestamp();
    auto rawFrame = m_engine->decodeRtpPacket(packet);

    if (!rawFrame.has_value()) {
        return std::nullopt;
    }

    return DecodedVideoFrame{std::move(*rawFrame), ts, VideoCodecType::VP8};
}

/// Returns VideoCodecType::VP8.
auto Vp8DecoderStage::codec() const noexcept -> VideoCodecType {
    return VideoCodecType::VP8;
}

/// Checks whether GStreamer VP8 decoder is operational.
auto Vp8DecoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::video
