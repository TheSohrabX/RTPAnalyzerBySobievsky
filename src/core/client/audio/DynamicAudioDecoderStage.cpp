#include "DynamicAudioDecoderStage.h"

#include <chrono>

#include "OpusDecoderStage.h"
#include "PcmuDecoderStage.h"

namespace core::audio {

/// Constructs dynamic audio decoder with payload type mapping.
DynamicAudioDecoderStage::DynamicAudioDecoderStage(AudioDecoderMapConfig config) : m_config{config} {
}

/// Destructor.
DynamicAudioDecoderStage::~DynamicAudioDecoderStage() = default;

/// Registers callback invoked once first frame after codec switch decodes.
void DynamicAudioDecoderStage::setCodecSwitchCallback(SwitchCallback callback) {
    m_switchCallback = std::move(callback);
}

/// Maps an RTP payload type to a supported AudioCodecType.
auto DynamicAudioDecoderStage::resolveCodec(uint8_t payloadType) const noexcept -> std::optional<AudioCodecType> {
    if (payloadType == m_config.payloadTypeOpus) {
        return AudioCodecType::Opus;
    }

    if (payloadType == m_config.payloadTypePcmu) {
        return AudioCodecType::Pcmu;
    }

    return std::nullopt;
}

/// Instantiates a fresh decoder strategy for the specified codec.
void DynamicAudioDecoderStage::activateDecoder(AudioCodecType codec, uint8_t payloadType) {
    m_activeCodec = codec;
    m_activePayloadType = payloadType;
    m_hasActiveDecoder = true;

    if (codec == AudioCodecType::Opus) {
        m_activeDecoder = std::make_unique<OpusDecoderStage>(payloadType);
    } else {
        m_activeDecoder = std::make_unique<PcmuDecoderStage>(payloadType);
    }
}

/// Detects payload type, switches decoder if needed, and decodes RTP packet.
auto DynamicAudioDecoderStage::process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> {
    const auto detected = resolveCodec(packet.payloadType());

    if (!detected.has_value()) {
        return std::nullopt;
    }

    if (!m_hasActiveDecoder || *detected != m_activeCodec) {
        m_previousCodec = m_hasActiveDecoder ? m_activeCodec : *detected;
        m_awaitingSwitchRecovery = m_hasActiveDecoder;
        m_switchStartUs = currentSteadyUs();
        activateDecoder(*detected, packet.payloadType());
    }

    auto decoded = m_activeDecoder ? m_activeDecoder->process(std::move(packet)) : std::nullopt;

    if (decoded.has_value() && m_awaitingSwitchRecovery) {
        m_awaitingSwitchRecovery = false;

        if (m_switchCallback) {
            const double pauseMs = static_cast<double>(currentSteadyUs() - m_switchStartUs) / 1000.0;
            m_switchCallback(AudioCodecSwitchEvent{m_previousCodec, m_activeCodec, m_activePayloadType, pauseMs});
        }
    }

    return decoded;
}

/// Returns currently active audio codec.
auto DynamicAudioDecoderStage::codec() const noexcept -> AudioCodecType {
    return m_activeCodec;
}

/// Checks whether active decoder strategy is operational.
auto DynamicAudioDecoderStage::isOperational() const noexcept -> bool {
    return m_activeDecoder && m_activeDecoder->isOperational();
}

/// Returns monotonic steady-clock timestamp in microseconds.
auto DynamicAudioDecoderStage::currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace core::audio
