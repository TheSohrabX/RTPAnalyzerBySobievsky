#include "H264DecoderStage.h"

#include <string>

namespace core::video {

namespace {

/// Builds GStreamer parameters for low-latency H.264 RTP depayloading and decoding.
auto makeH264DecoderParams(uint8_t pt) -> GstVideoDecoderParams {
    return GstVideoDecoderParams{
        .inputCaps = "application/x-rtp,media=video,clock-rate=90000,encoding-name=H264,payload=" + std::to_string(pt),
        .depayDecodeChain = "rtph264depay ! h264parse ! avdec_h264 max-threads=1"
    };
}

} // namespace

/// Constructs H.264 decoder stage for specified payload type.
H264DecoderStage::H264DecoderStage(uint8_t payloadType)
    : m_engine{std::make_unique<GstVideoDecoderEngine>(makeH264DecoderParams(payloadType))} {
}

/// Destructor.
H264DecoderStage::~H264DecoderStage() = default;

/// Feeds one H.264 RTP packet and returns decoded RGBA frame when ready.
auto H264DecoderStage::process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> {
    if (!m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const uint32_t ts = packet.timestamp();
    auto rawFrame = m_engine->decodeRtpPacket(packet);

    if (!rawFrame.has_value()) {
        return std::nullopt;
    }

    return DecodedVideoFrame{std::move(*rawFrame), ts, VideoCodecType::H264};
}

/// Returns VideoCodecType::H264.
auto H264DecoderStage::codec() const noexcept -> VideoCodecType {
    return VideoCodecType::H264;
}

/// Checks whether GStreamer H.264 decoder is operational.
auto H264DecoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::video
