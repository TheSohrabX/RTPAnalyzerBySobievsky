#include "PcmuDecoderStage.h"

#include <string>

namespace core::audio {

namespace {

/// Builds GStreamer parameters for PCMU RTP depayloading and decoding.
auto makePcmuDecoderParams(uint8_t pt) -> GstAudioDecoderParams {
    return GstAudioDecoderParams{
        .inputCaps = "application/x-rtp,media=audio,clock-rate=8000,encoding-name=PCMU,payload=" + std::to_string(pt),
        .depayDecodeChain = "rtppcmudepay ! mulawdec",
        .outputSampleRate = 48'000,
        .outputChannels = 2
    };
}

} // namespace

/// Constructs PCMU decoder stage for specified payload type.
PcmuDecoderStage::PcmuDecoderStage(uint8_t payloadType)
    : m_engine{std::make_unique<GstAudioDecoderEngine>(makePcmuDecoderParams(payloadType))} {
}

/// Destructor.
PcmuDecoderStage::~PcmuDecoderStage() = default;

/// Feeds one PCMU RTP packet and returns resampled 48kHz stereo S16LE PCM.
auto PcmuDecoderStage::process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> {
    if (!m_engine || !m_engine->isOperational()) {
        return std::nullopt;
    }

    const uint32_t ts = packet.timestamp();
    auto rawFrame = m_engine->decodeRtpPacket(packet);

    if (!rawFrame.has_value()) {
        return std::nullopt;
    }

    return DecodedAudioFrame{std::move(*rawFrame), ts, AudioCodecType::Pcmu};
}

/// Returns AudioCodecType::Pcmu.
auto PcmuDecoderStage::codec() const noexcept -> AudioCodecType {
    return AudioCodecType::Pcmu;
}

/// Checks whether underlying PCMU decoder is operational.
auto PcmuDecoderStage::isOperational() const noexcept -> bool {
    return m_engine && m_engine->isOperational();
}

} // namespace core::audio
