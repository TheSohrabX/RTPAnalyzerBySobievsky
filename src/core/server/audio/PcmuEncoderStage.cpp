#include "PcmuEncoderStage.h"

namespace core::audio {

namespace {

/// Builds GStreamer encoder parameters for PCMU from stage configuration.
auto makePcmuParams(const AudioEncoderConfig& config) -> GstAudioEncoderParams {
    return GstAudioEncoderParams{
        .encoderPlugin = "mulawenc",
        .sampleRate = config.sampleRate,
        .channels = config.channelCount,
        .bitrateKbps = 64,
        .qualityProfile = config.qualityProfile
    };
}

} // namespace

/// Constructs PCMU encoder with configuration.
PcmuEncoderStage::PcmuEncoderStage(AudioEncoderConfig config)
    : m_config{config}, m_engine{std::make_unique<GstAudioEncoderEngine>(makePcmuParams(config))} {
}

/// Destructor.
PcmuEncoderStage::~PcmuEncoderStage() = default;

/// Move constructor.
PcmuEncoderStage::PcmuEncoderStage(PcmuEncoderStage&&) noexcept = default;

/// Move assignment.
auto PcmuEncoderStage::operator=(PcmuEncoderStage&&) noexcept -> PcmuEncoderStage& = default;

/// Encodes a raw audio frame into a PCMU packet.
auto PcmuEncoderStage::process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> {
    if (!frame.isValid() || !m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const auto& rawData = frame.payload();
    auto encodedBytes = m_engine->encodeFrame(rawData.data(), rawData.size(), frame.ptsUs());

    if (!encodedBytes.has_value() || encodedBytes->empty()) {
        return std::nullopt;
    }

    return EncodedAudioPacket{AudioCodecType::Pcmu, std::move(*encodedBytes), frame.ptsUs()};
}

/// Bitrate is standard 64 kbps for PCMU (no-op).
void PcmuEncoderStage::setBitrate(uint32_t bitrateKbps) {
    m_config.bitrateKbps = bitrateKbps;
}

/// Quality profile is fixed for G.711 PCMU (no-op).
void PcmuEncoderStage::setQualityProfile(AudioQualityProfile profile) {
    m_config.qualityProfile = profile;
}

/// Returns PCMU codec identifier.
auto PcmuEncoderStage::codec() const noexcept -> AudioCodecType {
    return AudioCodecType::Pcmu;
}

/// Checks if encoder engine is running.
auto PcmuEncoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::audio
