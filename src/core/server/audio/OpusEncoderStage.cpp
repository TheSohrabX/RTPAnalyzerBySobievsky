#include "OpusEncoderStage.h"

namespace core::audio {

namespace {

/// Builds GStreamer encoder parameters for Opus from stage configuration.
auto makeOpusParams(const AudioEncoderConfig& config) -> GstAudioEncoderParams {
    return GstAudioEncoderParams{
        .encoderPlugin = "opusenc",
        .sampleRate = config.sampleRate,
        .channels = config.channelCount,
        .bitrateKbps = config.bitrateKbps,
        .qualityProfile = config.qualityProfile
    };
}

} // namespace

/// Constructs Opus encoder with configuration.
OpusEncoderStage::OpusEncoderStage(AudioEncoderConfig config)
    : m_config{config}, m_engine{std::make_unique<GstAudioEncoderEngine>(makeOpusParams(config))} {
}

/// Destructor.
OpusEncoderStage::~OpusEncoderStage() = default;

/// Move constructor.
OpusEncoderStage::OpusEncoderStage(OpusEncoderStage&&) noexcept = default;

/// Move assignment.
auto OpusEncoderStage::operator=(OpusEncoderStage&&) noexcept -> OpusEncoderStage& = default;

/// Encodes a raw audio frame into an Opus packet.
auto OpusEncoderStage::process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> {
    if (!frame.isValid() || !m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const auto& rawData = frame.payload();
    auto encodedBytes = m_engine->encodeFrame(rawData.data(), rawData.size(), frame.ptsUs());

    if (!encodedBytes.has_value() || encodedBytes->empty()) {
        return std::nullopt;
    }

    return EncodedAudioPacket{AudioCodecType::Opus, std::move(*encodedBytes), frame.ptsUs()};
}

/// Dynamically updates target bitrate.
void OpusEncoderStage::setBitrate(uint32_t bitrateKbps) {
    m_config.bitrateKbps = bitrateKbps;

    if (m_engine) {
        m_engine->updateBitrate(bitrateKbps);
    }
}

/// Dynamically updates Opus quality profile.
void OpusEncoderStage::setQualityProfile(AudioQualityProfile profile) {
    m_config.qualityProfile = profile;

    if (m_engine) {
        m_engine->updateQualityProfile(profile);
    }
}

/// Returns Opus codec identifier.
auto OpusEncoderStage::codec() const noexcept -> AudioCodecType {
    return AudioCodecType::Opus;
}

/// Checks if encoder engine is running.
auto OpusEncoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::audio
