#include "OpusDecoderStage.h"

#include <string>

namespace core::audio {

namespace {

/// Builds GStreamer parameters for Opus RTP depayloading and PLC decoding.
auto makeOpusDecoderParams(uint8_t pt) -> GstAudioDecoderParams {
    return GstAudioDecoderParams{
        .inputCaps = "application/x-rtp,media=audio,clock-rate=48000,encoding-name=OPUS,payload=" + std::to_string(pt),
        .depayDecodeChain = "rtpopusdepay ! opusdec plc=true",
        .outputSampleRate = 48'000,
        .outputChannels = 2
    };
}

} // namespace

/// Constructs Opus decoder stage for specified payload type.
OpusDecoderStage::OpusDecoderStage(uint8_t payloadType)
    : m_engine{std::make_unique<GstAudioDecoderEngine>(makeOpusDecoderParams(payloadType))} {
}

/// Destructor.
OpusDecoderStage::~OpusDecoderStage() = default;

/// Feeds one Opus RTP packet and returns decoded 48kHz stereo S16LE PCM.
auto OpusDecoderStage::process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> {
    if (!m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const uint32_t ts = packet.timestamp();
    auto rawFrame = m_engine->decodeRtpPacket(packet);

    if (!rawFrame.has_value()) {
        return std::nullopt;
    }

    return DecodedAudioFrame{std::move(*rawFrame), ts, AudioCodecType::Opus};
}

/// Returns AudioCodecType::Opus.
auto OpusDecoderStage::codec() const noexcept -> AudioCodecType {
    return AudioCodecType::Opus;
}

/// Checks whether underlying Opus decoder is operational.
auto OpusDecoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::audio
