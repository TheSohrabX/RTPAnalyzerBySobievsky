#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "GstEncoderEngine.h"
#include "IVideoEncoderStage.h"

namespace core::video {

/// Concrete VP8 video encoder stage leveraging GStreamer vp8enc.
class VP8EncoderStage : public IVideoEncoderStage {
public:
    /// Constructs VP8 encoder with configuration.
    explicit VP8EncoderStage(VideoEncoderConfig config);

    /// Destructor.
    ~VP8EncoderStage() override;

    /// Encodes a raw video frame into a VP8 packet.
    auto process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> override;

    /// Dynamically updates target bitrate on the live encoder.
    void setBitrate(uint32_t bitrateKbps) override;

    /// Dynamically updates target framerate.
    void setFrameRate(uint32_t frameRate) override;

    /// Dynamically updates target resolution.
    void setResolution(uint32_t width, uint32_t height) override;

    /// Returns VP8 codec identifier.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType override;

private:
    VideoEncoderConfig m_config{};
    std::unique_ptr<GstEncoderEngine> m_engine{};
};

} // namespace core::video
