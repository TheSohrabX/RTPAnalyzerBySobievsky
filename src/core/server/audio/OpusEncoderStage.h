#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "GstAudioEncoderEngine.h"
#include "IAudioEncoderStage.h"

namespace core::audio {

/// Concrete Opus audio encoder stage.
class OpusEncoderStage : public IAudioEncoderStage {
public:
    /// Constructs Opus encoder with configuration.
    explicit OpusEncoderStage(AudioEncoderConfig config);

    /// Destructor.
    ~OpusEncoderStage() override;

    /// Move constructor.
    OpusEncoderStage(OpusEncoderStage&&) noexcept;

    /// Move assignment.
    auto operator=(OpusEncoderStage&&) noexcept -> OpusEncoderStage&;

    /// Encodes a raw audio frame into an Opus packet.
    auto process(RawAudioFrame frame) -> std::optional<EncodedAudioPacket> override;

    /// Dynamically updates target bitrate.
    void setBitrate(uint32_t bitrateKbps) override;

    /// Dynamically updates Opus quality profile.
    void setQualityProfile(AudioQualityProfile profile) override;

    /// Returns Opus codec identifier.
    [[nodiscard]] auto codec() const noexcept -> AudioCodecType override;

    /// Checks if encoder engine is running.
    [[nodiscard]] auto isOperational() const noexcept -> bool;

private:
    AudioEncoderConfig m_config{};
    std::unique_ptr<GstAudioEncoderEngine> m_engine{};
};

} // namespace core::audio
