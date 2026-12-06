#include "H264EncoderStage.h"

namespace core::video {

namespace {

/// Builds GStreamer encoder parameters for H.264 from stage configuration.
auto makeH264Params(const VideoEncoderConfig& config) -> GstVideoEncoderParams {
    const uint32_t inW = (config.inputWidth > 0) ? config.inputWidth : config.width;
    const uint32_t inH = (config.inputHeight > 0) ? config.inputHeight : config.height;

    return GstVideoEncoderParams{
        .encoderPlugin = "x264enc",
        .inputWidth = inW,
        .inputHeight = inH,
        .outputWidth = config.width,
        .outputHeight = config.height,
        .fps = config.frameRate,
        .bitrateKbps = config.bitrateKbps
    };
}

} // namespace

/// Constructs H.264 encoder with configuration.
H264EncoderStage::H264EncoderStage(VideoEncoderConfig config)
    : m_config{config}, m_engine{std::make_unique<GstEncoderEngine>(makeH264Params(config))} {
}

/// Destructor.
H264EncoderStage::~H264EncoderStage() = default;

/// Move constructor.
H264EncoderStage::H264EncoderStage(H264EncoderStage&&) noexcept = default;

/// Move assignment operator.
auto H264EncoderStage::operator=(H264EncoderStage&&) noexcept -> H264EncoderStage& = default;

/// Encodes a raw video frame into an H.264 packet.
auto H264EncoderStage::process(RawVideoFrame frame) -> std::optional<EncodedVideoPacket> {
    if (!frame.isValid() || !m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const auto& rawData = frame.payload();
    auto encoded = m_engine->encodeFrame(rawData.data(), rawData.size(), frame.ptsUs());

    if (!encoded.has_value() || encoded->bytes.empty()) {
        return std::nullopt;
    }

    return EncodedVideoPacket{VideoCodecType::H264, std::move(encoded->bytes), frame.ptsUs(), encoded->isKeyFrame};
}

/// Dynamically updates target bitrate on the live encoder.
void H264EncoderStage::setBitrate(uint32_t bitrateKbps) {
    m_config.bitrateKbps = bitrateKbps;

    if (m_engine) {
        m_engine->updateBitrate(bitrateKbps);
    }
}

/// Dynamically updates target framerate.
void H264EncoderStage::setFrameRate(uint32_t frameRate) {
    m_config.frameRate = frameRate;

    if (m_engine) {
        m_engine->updateFrameRate(frameRate);
    }
}

/// Dynamically updates target resolution.
void H264EncoderStage::setResolution(uint32_t width, uint32_t height) {
    m_config.width = width;
    m_config.height = height;

    if (m_engine) {
        m_engine->updateResolution(width, height);
    }
}

/// Returns H.264 codec identifier.
auto H264EncoderStage::codec() const noexcept -> VideoCodecType {
    return VideoCodecType::H264;
}

/// Checks if encoder engine is running.
auto H264EncoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

/// Inspects NAL unit header to detect IDR slice (type 5).
auto H264EncoderStage::detectH264Keyframe(const std::vector<uint8_t>& bytes) noexcept -> bool {
    for (size_t i = 0; i + 4 < bytes.size(); ++i) {
        if (bytes[i] == 0 && bytes[i + 1] == 0 && bytes[i + 2] == 1) {
            const uint8_t nalType = bytes[i + 3] & 0x1F;

            if (nalType == 5 || nalType == 7) {
                return true;
            }
        }
    }

    return false;
}

} // namespace core::video
