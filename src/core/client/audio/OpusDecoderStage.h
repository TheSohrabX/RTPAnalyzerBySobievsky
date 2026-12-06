#pragma once

#include <memory>

#include "GstAudioDecoderEngine.h"
#include "IAudioDecoderStage.h"

namespace core::audio {

/// Concrete Opus RTP audio decoder stage (Payload Type 98).
class OpusDecoderStage final : public IAudioDecoderStage {
public:
    /// Constructs Opus decoder stage for specified payload type.
    explicit OpusDecoderStage(uint8_t payloadType = 98);

    /// Destructor.
    ~OpusDecoderStage() override;

    /// Feeds one Opus RTP packet and returns decoded 48kHz stereo S16LE PCM.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> override;

    /// Returns AudioCodecType::Opus.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType override;

    /// Checks whether underlying Opus decoder is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool override;

private:
    std::unique_ptr<GstAudioDecoderEngine> m_engine{};
};

} // namespace core::audio
