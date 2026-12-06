#pragma once

#include <memory>

#include "GstAudioDecoderEngine.h"
#include "IAudioDecoderStage.h"

namespace core::audio {

/// Concrete G.711 PCMU RTP audio decoder stage (Payload Type 0).
class PcmuDecoderStage final : public IAudioDecoderStage {
public:
    /// Constructs PCMU decoder stage for specified payload type.
    explicit PcmuDecoderStage(uint8_t payloadType = 0);

    /// Destructor.
    ~PcmuDecoderStage() override;

    /// Feeds one PCMU RTP packet and returns resampled 48kHz stereo S16LE PCM.
    auto process(core::network::RtpPacket packet) -> std::optional<DecodedAudioFrame> override;

    /// Returns AudioCodecType::Pcmu.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType override;

    /// Checks whether underlying PCMU decoder is operational.
    [[nodiscard]] auto isOperational() const noexcept -> bool override;

private:
    std::unique_ptr<GstAudioDecoderEngine> m_engine{};
};

} // namespace core::audio
