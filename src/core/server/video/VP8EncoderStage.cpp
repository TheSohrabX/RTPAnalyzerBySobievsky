#include "VP8EncoderStage.h"

namespace core::video {

namespace {

/// Builds GStreamer encoder parameters for VP8 from stage configuration.
auto makeVp8Params(const VideoEncoderConfig& config) -> GstVideoEncoderParams {
    const uint32_t inW = (config.inputWidth > 0) ? config.inputWidth : config.width;
    const uint32_t inH = (config.inputHeight > 0) ? config.inputHeight : config.height;

    return GstVideoEncoderParams{
        .encoderPlugin = "vp8enc",
        .inputWidth = inW,
        .inputHeight = inH,
        .outputWidth = config.width,
        .outputHeight = config.height,
        .fps = config.frameRate,
        .bitrateKbps = config.bitrateKbps
    };
}

} // namespace

/// Constructs VP8 encoder with configuration.
VP8EncoderStage::VP8EncoderStage(VideoEncoderConfig config)
    : m_config{config}, m_engine{std::make_unique<GstEncoderEngine>(makeVp8Params(config))} {
}

/// Destructor.
VP8EncoderStage::~VP8EncoderStage() = default;

/// Encodes a raw video frame into a VP8 packet.
auto VP8EncoderStage::process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> {
    if (!frame.isValid() || !m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const auto& rawData = frame.payload();
    auto encoded = m_engine->encodeFrame(rawData.data(), rawData.size(), frame.ptsUs());

    if (!encoded.has_value() || encoded->bytes.empty()) {
        return std::nullopt;
    }

    return EncodedVideoPacket{VideoCodecType::VP8, std::move(encoded->bytes), frame.ptsUs(), encoded->isKeyFrame};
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

    if (m_engine) {
        m_engine->updateFrameRate(frameRate);
    }
}

/// Dynamically updates target resolution.
void VP8EncoderStage::setResolution(uint32_t width, uint32_t height) {
    m_config.width = width;
    m_config.height = height;

    if (m_engine) {
        m_engine->updateResolution(width, height);
    }
}

/// Returns VP8 codec identifier.
auto VP8EncoderStage::codec() const noexcept -> VideoCodecType {
    return VideoCodecType::VP8;
}

} // namespace core::video
