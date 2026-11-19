#include "PcmuEncoderStage.h"

namespace core::audio {

/// Constructs PCMU encoder with configuration.
PcmuEncoderStage::PcmuEncoderStage(AudioEncoderConfig config)
    : m_config{config},
      m_engine{std::make_unique<GstAudioEncoderEngine>(
          "mulawenc", config.sampleRate, config.channelCount, config.bitrateKbps)} {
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

/// Returns PCMU codec identifier.
auto PcmuEncoderStage::codec() const noexcept -> AudioCodecType {
    return AudioCodecType::Pcmu;
}

/// Checks if encoder engine is running.
auto PcmuEncoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::audio
