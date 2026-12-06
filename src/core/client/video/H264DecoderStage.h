#pragma once

#include <memory>

#include "GstVideoDecoderEngine.h"
#include "IVideoDecoderStage.h"

namespace core::video {

/// Concrete H.264 RTP video decoder stage (Payload Type 96).
class H264DecoderStage final : public IVideoDecoderStage {
public:
    /// Constructs H.264 decoder stage for specified payload type.
    explicit H264DecoderStage(uint8_t payloadType = 96);

    /// Destructor.
    ~H264DecoderStage() override;

    /// Feeds one H.264 RTP packet and returns decoded RGBA frame when ready.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> override;

    /// Returns VideoCodecType::H264.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType override;

    /// Checks whether GStreamer H.264 decoder is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool override;

private:
    std::unique_ptr<GstVideoDecoderEngine> m_engine{};
};

} // namespace core::video
