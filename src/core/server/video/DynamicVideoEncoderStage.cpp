#include "DynamicVideoEncoderStage.h"

namespace core::video {

/// Constructs dispatcher with initial configuration.
DynamicVideoEncoderStage::DynamicVideoEncoderStage(VideoEncoderConfig config) : m_config{config} {
    recreateEncoder();
}

/// Destructor.
DynamicVideoEncoderStage::~DynamicVideoEncoderStage() = default;

/// Delegates encoding to the active codec strategy.
auto DynamicVideoEncoderStage::process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> {
    if (!m_activeEncoder) {
        return std::nullopt;
    }
    return m_activeEncoder->process(std::move(frame));
}

/// Dynamically switches codec without tearing down the parent pipeline.
void DynamicVideoEncoderStage::switchCodec(VideoCodecType newCodec) {
    if (m_config.codec == newCodec) {
        return;
    }
    m_config.codec = newCodec;
    recreateEncoder();
}

/// Dynamically updates target bitrate.
void DynamicVideoEncoderStage::setBitrate(uint32_t bitrateKbps) {
    m_config.bitrateKbps = bitrateKbps;
    if (m_activeEncoder) {
        m_activeEncoder->setBitrate(bitrateKbps);
    }
}

/// Dynamically updates target framerate.
void DynamicVideoEncoderStage::setFrameRate(uint32_t frameRate) {
    m_config.frameRate = frameRate;
    if (m_activeEncoder) {
        m_activeEncoder->setFrameRate(frameRate);
    }
}

void
DynamicVideoEncoderStage::setResolution(uint32_t width, uint32_t height)
{
    m_config.width  = width;
    m_config.height = height;
    if(m_activeEncoder)
    {
        m_activeEncoder->setResolution(width, height);
    }
}

/// Returns current active codec.
auto DynamicVideoEncoderStage::codec() const noexcept -> VideoCodecType {
    return m_config.codec;
}

/// Instantiates active encoder based on codec selection.
void DynamicVideoEncoderStage::recreateEncoder() {
    if (m_config.codec == VideoCodecType::H264) {
        m_activeEncoder = std::make_unique<H264EncoderStage>(m_config);
    } else {
        m_activeEncoder = std::make_unique<VP8EncoderStage>(m_config);
    }
}

} // namespace core::video
