#include "VP8EncoderStage.h"

namespace core::video {

/// Constructs VP8 encoder with configuration.
VP8EncoderStage::VP8EncoderStage(VideoEncoderConfig config)
    : m_config{config},
      m_engine{std::make_unique<GstEncoderEngine>(
          "vp8enc", config.width, config.height, config.frameRate, config.bitrateKbps)} {
}

/// Destructor.
VP8EncoderStage::~VP8EncoderStage() = default;

/// Encodes a raw video frame into a VP8 packet.
auto VP8EncoderStage::process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> {
    if (!frame.isValid() || !m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const auto& rawData = frame.payload();
    auto encodedBytes = m_engine->encodeFrame(rawData.data(), rawData.size(), frame.ptsUs());

    if(!encodedBytes.has_value() || encodedBytes->first.empty())
    {
        return std::nullopt;
    }

    // const bool isKeyframe = ((*encodedBytes)[0] & 0x01) == 0;
    return EncodedVideoPacket {VideoCodecType::VP8,
                               std::move(encodedBytes->first), frame.ptsUs(),
                               encodedBytes->second};
}

/// Dynamically updates target bitrate on the live encoder.
void VP8EncoderStage::setBitrate(uint32_t bitrateKbps) {
    m_config.bitrateKbps = bitrateKbps;

    if (m_engine) {
        m_engine->updateBitrate(bitrateKbps);
    }
}

/// Dynamically updates target framerate.
void VP8EncoderStage::setFrameRate(uint32_t frameRate) {
    m_config.frameRate = frameRate;

    if(m_engine)
    {
        m_engine->updateFrameRate(frameRate);
    }
}

void
VP8EncoderStage::setResolution(uint32_t width, uint32_t height)
{
    m_config.width  = width;
    m_config.height = height;

    if(m_engine)
    {
        m_engine->updateResolution(width, height);
    }
}

/// Returns VP8 codec identifier.
auto VP8EncoderStage::codec() const noexcept -> VideoCodecType {
    return VideoCodecType::VP8;
}

} // namespace core::video
