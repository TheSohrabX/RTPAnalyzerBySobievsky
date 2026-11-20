#pragma once

#include <memory>
#include <optional>
#include <utility>

#include "IVideoEncoderStage.h"
#include "H264EncoderStage.h"
#include "VP8EncoderStage.h"

namespace core::video {

/// Dynamic encoder switcher stage (Strategy Pattern) allowing on-the-fly codec changes.
class DynamicVideoEncoderStage : public IVideoEncoderStage {
public:
    /// Constructs dispatcher with initial configuration.
    explicit DynamicVideoEncoderStage(VideoEncoderConfig config);

    /// Destructor.
    ~DynamicVideoEncoderStage() override;

    /// Delegates encoding to the active codec strategy.
    auto process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> override;

    /// Dynamically switches codec without tearing down the parent pipeline.
    void switchCodec(VideoCodecType newCodec);

    /// Dynamically updates target bitrate.
    void setBitrate(uint32_t bitrateKbps) override;

    /// Dynamically updates target framerate.
    void setFrameRate(uint32_t frameRate) override;

    /// Dynamically updates target resolution.
    void setResolution(uint32_t width, uint32_t height) override;

    /// Returns current active codec.
    [[nodiscard]] auto codec() const noexcept -> VideoCodecType override;

private:
    /// Instantiates active encoder based on codec selection.
    void recreateEncoder();

    VideoEncoderConfig m_config{};
    std::unique_ptr<IVideoEncoderStage> m_activeEncoder{};
};

} // namespace core::video
