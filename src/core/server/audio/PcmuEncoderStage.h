#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "GstAudioEncoderEngine.h"
#include "IAudioEncoderStage.h"

namespace core::audio {

/// Concrete PCMU (G.711 mu-law) audio encoder stage.
class PcmuEncoderStage : public IAudioEncoderStage {
public:
    /// Constructs PCMU encoder with configuration.
    explicit PcmuEncoderStage(AudioEncoderConfig config);

    /// Destructor.
    ~PcmuEncoderStage() override;

    /// Move constructor.
    PcmuEncoderStage(PcmuEncoderStage&&) noexcept;

    /// Move assignment.
    auto operator=(PcmuEncoderStage&&) noexcept -> PcmuEncoderStage&;

    /// Encodes a raw audio frame into a PCMU packet.
    auto process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> override;

    /// Bitrate is standard 64 kbps for PCMU (no-op).
    void setBitrate(uint32_t bitrateKbps) override;

    /// Quality profile is fixed for G.711 PCMU (no-op).
    void setQualityProfile(AudioQualityProfile profile) override;

    /// Returns PCMU codec identifier.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType override;

    /// Checks if encoder engine is running.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    AudioEncoderConfig m_config{};
    std::unique_ptr<GstAudioEncoderEngine> m_engine{};
};

} // namespace core::audio
