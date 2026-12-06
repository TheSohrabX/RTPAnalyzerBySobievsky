#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "Pipeline.h"
#include "RawVideoFrame.h"
#include "EncodedVideoPacket.h"

namespace core::video {

/// Dynamic configuration parameters for video encoding.
struct VideoEncoderConfig {
    VideoCodecType codec{VideoCodecType::H264};
    uint32_t inputWidth{640};
    uint32_t inputHeight{480};
    uint32_t width{640};
    uint32_t height{480};
    uint32_t frameRate{30};
    uint32_t bitrateKbps{2000};
};

/// Pure abstract interface for video encoder stages (Strategy Pattern).
class IVideoEncoderStage : public core::pipeline::IPipelineStage<RawVideoFrame, EncodedVideoPacket> {
public:
    /// Virtual destructor.
    ~IVideoEncoderStage() override = default;

    /// Encodes a raw video frame into an encoded packet.
    auto process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> override = 0;

    /// Dynamically updates target bitrate in kbps without restarting pipeline.
    virtual void setBitrate(uint32_t bitrateKbps) = 0;

    /// Dynamically updates target framerate.
    virtual void setFrameRate(uint32_t frameRate) = 0;

    /// Dynamically updates target resolution.
    virtual void setResolution(uint32_t width, uint32_t height)         = 0;

    /// Queries current codec type of this encoder.
    [[nodiscard]] virtual auto codec() const noexcept -> VideoCodecType = 0;
};

} // namespace core::video
