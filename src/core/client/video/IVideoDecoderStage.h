#pragma once

#include <cstdint>
#include <optional>

#include "EncodedVideoPacket.h"
#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "RtpPacket.h"

namespace core::video {

/// Decoded RGBA video frame paired with its source RTP timestamp and codec.
struct DecodedVideoFrame {
    RawVideoFrame frame{};
    uint32_t rtpTimestamp{0};
    VideoCodecType codec{VideoCodecType::H264};
};

/// Abstract Strategy interface for client RTP video depayloader+decoder stages.
class IVideoDecoderStage : public core::pipeline::IPipelineStage<core::network::RtpPacket, DecodedVideoFrame> {
public:
    /// Virtual destructor.
    ~IVideoDecoderStage() override = default;

    /// Feeds one RTP packet and returns a decoded video frame when complete.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> override = 0;

    /// Returns codec handled by this decoder strategy.
    [[nodiscard]] virtual auto codec() const noexcept -> VideoCodecType = 0;

    /// Checks whether underlying GStreamer decoder pipeline is operational.
    [[nodiscard]] virtual auto isOperational() const noexcept -> bool = 0;
};

} // namespace core::video
