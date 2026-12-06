#pragma once

#include <memory>

#include "GstVideoDecoderEngine.h"
#include "IVideoDecoderStage.h"

namespace core::video {

/// Concrete VP8 RTP video decoder stage (Payload Type 97).
class Vp8DecoderStage final : public IVideoDecoderStage {
public:
    /// Constructs VP8 decoder stage for specified payload type.
    explicit Vp8DecoderStage(uint8_t payloadType = 97);

    /// Destructor.
    ~Vp8DecoderStage() override;

    /// Feeds one VP8 RTP packet and returns decoded RGBA frame when ready.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> override;

    /// Returns VideoCodecType::VP8.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType override;

    /// Checks whether GStreamer VP8 decoder is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool override;

private:
    std::unique_ptr<GstVideoDecoderEngine> m_engine{};
};

} // namespace core::video
