#include "DynamicAudioEncoderStage.h"

namespace core::audio {

/// Constructs dispatcher with initial configuration.
DynamicAudioEncoderStage::DynamicAudioEncoderStage(AudioEncoderConfig config) : m_config{config} {
    recreateEncoder();
}

/// Destructor.
DynamicAudioEncoderStage::~DynamicAudioEncoderStage() = default;

/// Encodes a raw audio frame using active strategy.
auto DynamicAudioEncoderStage::process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> {
    if (!m_activeEncoder) {
        return std::nullopt;
    }
    return m_activeEncoder->process(std::move(frame));
}

/// Dynamically switches codec without stopping pipeline.
void DynamicAudioEncoderStage::switchCodec(AudioCodecType newCodec) {
    if (m_config.codec == newCodec) {
        return;
    }
    m_config.codec = newCodec;
    recreateEncoder();
}

/// Dynamically updates target bitrate.
void DynamicAudioEncoderStage::setBitrate(uint32_t bitrateKbps) {
    m_config.bitrateKbps = bitrateKbps;

    if (m_activeEncoder) {
        m_activeEncoder->setBitrate(bitrateKbps);
    }
}

/// Dynamically updates audio quality profile.
void DynamicAudioEncoderStage::setQualityProfile(AudioQualityProfile profile) {
    m_config.qualityProfile = profile;

    if (m_activeEncoder) {
        m_activeEncoder->setQualityProfile(profile);
    }
}

/// Returns current active codec.
auto DynamicAudioEncoderStage::codec() const noexcept -> AudioCodecType {
    return m_config.codec;
}

/// Re-creates encoder according to selected codec.
void DynamicAudioEncoderStage::recreateEncoder() {
    if (m_config.codec == AudioCodecType::Opus) {
        m_activeEncoder = std::make_unique<OpusEncoderStage>(m_config);
    } else {
        m_activeEncoder = std::make_unique<PcmuEncoderStage>(m_config);
    }
}

} // namespace core::audio
