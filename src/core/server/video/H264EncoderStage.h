#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "GstEncoderEngine.h"
#include "IVideoEncoderStage.h"

namespace core::video {

/// Concrete H.264 video encoder stage leveraging GStreamer x264enc.
class H264EncoderStage : public IVideoEncoderStage {
public:
    /// Constructs H.264 encoder with configuration.
    explicit H264EncoderStage(VideoEncoderConfig config);

    /// Destructor.
    ~H264EncoderStage() override;

    /// Move constructor.
    H264EncoderStage(H264EncoderStage&&) noexcept;

    /// Move assignment operator.
    auto operator=(H264EncoderStage&&) noexcept -> H264EncoderStage&;


    /// Encodes a raw video frame into an H.264 packet.
    auto process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> override;

    /// Dynamically updates target bitrate on the live encoder.
    void setBitrate(uint32_t bitrateKbps) override;

    /// Dynamically updates target framerate.
    void setFrameRate(uint32_t frameRate) override;

    /// Dynamically updates target resolution.
    void setResolution(uint32_t width, uint32_t height) override;

    /// Returns H.264 codec identifier.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType override;

    /// Checks if encoder engine is running.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    /// Inspects NAL unit header to detect IDR slice (type 5).
    [[nodiscard]] static auto detectH264Keyframe(const std::vector<uint8_t>& bytes) noexcept -> bool;

    VideoEncoderConfig m_config{};
    std::unique_ptr<GstEncoderEngine> m_engine{};
};

} // namespace core::video
