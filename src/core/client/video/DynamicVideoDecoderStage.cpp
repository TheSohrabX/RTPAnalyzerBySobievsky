#include "DynamicVideoDecoderStage.h"

#include <chrono>

#include "H264DecoderStage.h"
#include "Vp8DecoderStage.h"

namespace core::video {

/// Constructs dynamic video decoder with payload type mapping.
DynamicVideoDecoderStage::DynamicVideoDecoderStage(VideoDecoderMapConfig config) : m_config{config} {
}

/// Destructor.
DynamicVideoDecoderStage::~DynamicVideoDecoderStage() = default;

/// Registers callback invoked once first frame after codec switch decodes.
void DynamicVideoDecoderStage::setCodecSwitchCallback(SwitchCallback callback) {
    m_switchCallback = std::move(callback);
}

/// Maps an RTP payload type to a supported VideoCodecType.
auto DynamicVideoDecoderStage::resolveCodec(uint8_t payloadType) const noexcept -> std::optional<VideoCodecType> {
    if (payloadType == m_config.payloadTypeH264) {
        return VideoCodecType::H264;
    }

    if (payloadType == m_config.payloadTypeVp8) {
        return VideoCodecType::VP8;
    }

    return std::nullopt;
}

/// Instantiates a fresh decoder strategy for the specified codec.
void DynamicVideoDecoderStage::activateDecoder(VideoCodecType codec, uint8_t payloadType) {
    m_activeCodec = codec;
    m_activePayloadType = payloadType;
    m_hasActiveDecoder = true;

    if (codec == VideoCodecType::H264) {
        m_activeDecoder = std::make_unique<H264DecoderStage>(payloadType);
    } else {
        m_activeDecoder = std::make_unique<Vp8DecoderStage>(payloadType);
    }
}

/// Detects payload type, switches decoder if needed, and decodes RTP packet.
auto DynamicVideoDecoderStage::process(core::network::RtpPacket packet) -> std::optional<DecodedVideoFrame> {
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
            m_switchCallback(VideoCodecSwitchEvent{m_previousCodec, m_activeCodec, m_activePayloadType, pauseMs});
        }
    }

    return decoded;
}

/// Returns currently active video codec.
auto DynamicVideoDecoderStage::codec() const noexcept -> VideoCodecType {
    return m_activeCodec;
}

/// Checks whether active decoder strategy is operational.
auto DynamicVideoDecoderStage::isOperational() const noexcept -> bool {
    return m_activeDecoder && m_activeDecoder->isOperational();
}

/// Returns monotonic steady-clock timestamp in microseconds.
auto DynamicVideoDecoderStage::currentSteadyUs() noexcept -> uint64_t {
    const auto epoch = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(epoch).count());
}

} // namespace core::video
