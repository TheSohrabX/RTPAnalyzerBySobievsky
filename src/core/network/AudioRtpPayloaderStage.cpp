#include "AudioRtpPayloaderStage.h"

namespace core::network {

/// Constructs audio RTP payloader stage.
AudioRtpPayloaderStage::AudioRtpPayloaderStage(AudioRtpConfig config)
    : m_config{config},
      m_opusEngine{std::make_unique<GstRtpPayloaderEngine>(
          "rtpopuspay", "audio/x-opus,channel-mapping-family=0", config.payloadTypeOpus, config.ssrc)},
      m_pcmuEngine{std::make_unique<GstRtpPayloaderEngine>(
          "rtppcmupay", "audio/x-mulaw,channels=1,rate=8000", config.payloadTypePcmu, config.ssrc)} {
}


/// Destructor.
AudioRtpPayloaderStage::~AudioRtpPayloaderStage() = default;

/// Move constructor.
AudioRtpPayloaderStage::AudioRtpPayloaderStage(AudioRtpPayloaderStage&&) noexcept = default;

/// Move assignment.
auto AudioRtpPayloaderStage::operator=(AudioRtpPayloaderStage&&) noexcept -> AudioRtpPayloaderStage& = default;


/// Payloads encoded audio packet into RTP packets.
auto AudioRtpPayloaderStage::process(core::audio::EncodedAudioPacket packet)
    -> std::optional<std::vector<RtpPacket>> {
    if (!packet.isValid()) {
        return std::nullopt;
    }

    auto& engine = (packet.codec() == core::audio::AudioCodecType::Opus) ? m_opusEngine : m_pcmuEngine;
    if (!engine || !engine->isOperational()) {
        return std::nullopt;
    }

    const auto& payload = packet.payload();
    auto packets = engine->packetize(payload.data(), payload.size(), packet.ptsUs());

    if (packets.empty()) {
        return std::nullopt;
    }

    return packets;
}

/// Dynamically updates SSRC.
void AudioRtpPayloaderStage::setSsrc(uint32_t ssrc) {
    m_config.ssrc = ssrc;
    if (m_opusEngine) m_opusEngine->updateSsrc(ssrc);
    if (m_pcmuEngine) m_pcmuEngine->updateSsrc(ssrc);
}

/// Dynamically updates dynamic payload type for Opus.
void AudioRtpPayloaderStage::setPayloadTypeOpus(uint8_t pt) {
    m_config.payloadTypeOpus = pt;
    if (m_opusEngine) m_opusEngine->updatePayloadType(pt);
}

} // namespace core::network
