#pragma once

#include <cstdint>
#include <optional>

#include "EncodedAudioPacket.h"
#include "Pipeline.h"
#include "RawAudioFrame.h"
#include "RtpPacket.h"

namespace core::audio {

/// Decoded normalized PCM audio frame paired with source RTP timestamp and codec.
struct DecodedAudioFrame {
    RawAudioFrame frame{};
    uint32_t rtpTimestamp{0};
    AudioCodecType codec{AudioCodecType::Opus};
};

/// Abstract Strategy interface for client RTP audio depayloader+decoder stages.
class IAudioDecoderStage : public core::pipeline::IPipelineStage<core::network::RtpPacket, DecodedAudioFrame> {
public:
    /// Virtual destructor.
    ~IAudioDecoderStage() override = default;

    /// Feeds one RTP audio packet and returns normalized 48kHz stereo S16LE PCM.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> override = 0;

    /// Returns audio codec handled by this decoder strategy.
    [[nodiscard]] virtual auto codec() const noexcept -> AudioCodecType = 0;

    /// Checks whether underlying GStreamer audio decoder is operational.
    [[nodiscard]] virtual auto isOperational() const noexcept -> bool = 0;
};

} // namespace core::audio
